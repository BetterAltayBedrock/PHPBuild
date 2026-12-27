/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file listener_join.c
 * @brief Endpoint signaling on the listener: announcement, join requests and answers built on the session's worker.
 */

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "api/listener/listener_record.h"
#include "api/session/session_control.h"
#include "core/base/container_of.h"
#include "core/encoding/bounded_text.h"
#include "core/log/log_fields.h"
#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "core/timing/timer_wheel.h"
#include "platform/runtime/runtime_access.h"
#include "platform/runtime/worker.h"
#include "security/identity/identity_assertion.h"
#include "signaling/endpoint/endpoint_names.h"
#include "signaling/negotiation/negotiation_error.h"
#include "transport/sdp/sdp_description.h"
#include "web/http/http_names.h"

#define LISTENER_JOIN_PREFIX        NETHERNET_ENDPOINT_PATH_JOIN "/"
#define LISTENER_CLAIMS_LIMIT       8193u /**< Longest player claims reported, with their terminator. */
#define LISTENER_ANNOUNCEMENT_LIMIT 2048u /**< Largest body of the server description. */
#define LISTENER_PARK               1u

/** @brief Join waiting for a download of the service keys. */
struct nethernet_listener_parked_join {
    nethernet_listener_parked_join *next;  /**< Next waiting join. */
    nethernet_listener *listener;          /**< Listener. */
    nethernet_http_exchange *exchange;     /**< Request to answer. */
    const nethernet_http_message *request; /**< Request, valid until answered. */
    nethernet_timer timer;                 /**< Ends the wait. */
};

/** @brief Join request travelling to the session's worker and back. */
typedef struct listener_join_task {
    nethernet_worker_task task;                              /**< Queue entry; first member. */
    nethernet_listener *listener;                            /**< Listener; holds a reference. */
    nethernet_listener_slot *slot;                           /**< Worker chosen for the session. */
    nethernet_listener_reply reply;                          /**< Where the answer goes. */
    nethernet_session *session;                              /**< Session kept for LAN candidates, or null. */
    nethernet_session_events events;                         /**< Callbacks chosen by the application. */
    char network_id[NETHERNET_SESSION_NETWORK_ID_LIMIT + 1]; /**< Peer network ID. */
    char *identity;                                          /**< Host identity attribute to include. */
    size_t identity_size;                                    /**< Its size with terminator. */
    char *offer;                                             /**< Offer text. */
    size_t offer_size;                                       /**< Its size. */
    char *answer;                                            /**< Answer text once built. */
    size_t answer_size;                                      /**< Its size. */
    char *candidates;                                        /**< Candidate lines for LAN, or null. */
    size_t candidates_size;                                  /**< Their size. */
    nethernet_status status;                                 /**< Outcome. */
} listener_join_task;

static void join_task_free(listener_join_task *join)
{
    const nethernet_allocator *allocator = join->listener->allocator;

    if (join->identity != NULL) {
        nethernet_release(allocator, join->identity, join->identity_size);
    }

    if (join->offer != NULL) {
        nethernet_release(allocator, join->offer, join->offer_size);
    }

    if (join->answer != NULL) {
        nethernet_release(allocator, join->answer, join->answer_size + 1);
    }

    if (join->candidates != NULL) {
        nethernet_release(allocator, join->candidates, join->candidates_size + 1);
    }

    if (join->session != NULL) {
        nethernet_session_release(join->session);
    }

    nethernet_listener *listener = join->listener;
    nethernet_release(allocator, join, sizeof(*join));
    nethernet_listener_release(listener);
}

static int64_t join_unix_time(void)
{
    return time(NULL);
}

static void join_session_closed(void *context, nethernet_session *session, const nethernet_close_reason reason)
{
    (void)session;
    (void)reason;
    nethernet_listener_slot *slot = context;
    nethernet_atomic_u32_fetch_sub(&slot->sessions, 1);
    nethernet_atomic_u32_fetch_sub(&slot->listener->sessions, 1);
}

static void join_respond(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    listener_join_task *join = NETHERNET_CONTAINER_OF(task, listener_join_task, task);

    if (join->status == NETHERNET_STATUS_OK) {
        nethernet_listener_reply_answer(join->listener, &join->reply, join->session, join->answer, join->answer_size,
                                        join->candidates, join->candidates_size);
    } else {
        const uint16_t refusal = join->status == NETHERNET_STATUS_MALFORMED
                                     ? NETHERNET_HTTP_BAD_REQUEST
                                     : NETHERNET_HTTP_SERVICE_UNAVAILABLE;
        nethernet_listener_reply_refusal(join->listener, &join->reply, refusal);
    }

    if (join->status != NETHERNET_STATUS_OK && join->reply.form != NETHERNET_SIGNALING_ENDPOINT) {
        nethernet_listener_conversation_end(join->listener, join->reply.peer, join->reply.connection_id);
    }

    join_task_free(join);
}

/* LAN and Xbox answers carry no candidates; they follow as separate signals, as the game sends them. */
static nethernet_status join_build_answer(listener_join_task *join, nethernet_session *session)
{
    const bool lan = join->reply.form == NETHERNET_SIGNALING_LAN || join->reply.form == NETHERNET_SIGNALING_XBOX;
    const nethernet_allocator *allocator = join->listener->allocator;
    nethernet_status status = nethernet_session_apply_remote(session, join->offer, join->offer_size);
    const nethernet_session_description description = {.identity = join->identity, .trickle = lan};
    size_t size = 0;

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_session_describe(session, &description, NULL, 0, &size);
        status = status == NETHERNET_STATUS_BUFFER_TOO_SMALL ? NETHERNET_STATUS_OK : status;
    }

    if (status == NETHERNET_STATUS_OK) {
        join->answer = nethernet_allocate(allocator, size + 1, 1);
        status = join->answer == NULL
                     ? NETHERNET_STATUS_OUT_OF_MEMORY
                     : nethernet_session_describe(session, &description, join->answer, size + 1, &join->answer_size);
    }

    if (status == NETHERNET_STATUS_OK && lan) {
        (void)nethernet_session_candidate_lines(session, NULL, 0, &size);
        join->candidates = nethernet_allocate(allocator, size + 1, 1);
        status = join->candidates == NULL
                     ? NETHERNET_STATUS_OUT_OF_MEMORY
                     : nethernet_session_candidate_lines(session, join->candidates, size + 1, &join->candidates_size);
    }

    if (status == NETHERNET_STATUS_OK && lan) {
        nethernet_session_retain(session);
        join->session = session;
    }

    return status;
}

static void join_create_session(nethernet_worker_task *task, nethernet_worker *worker)
{
    listener_join_task *join = NETHERNET_CONTAINER_OF(task, listener_join_task, task);
    nethernet_listener *listener = join->listener;
    nethernet_session *session = NULL;
    const nethernet_session_setup setup = {
        .port = join->slot->port,
        .credentials = listener->credentials,
        .offerer = false,
        .form = join->reply.form,
        .network_id = join->network_id,
        .limits = &listener->config.limits,
        .events = &join->events,
        .observer = {.on_closed = join_session_closed, .context = join->slot},
        .relay_only = listener->config.relay_only,
    };
    nethernet_ice_candidate relayed;

    if (join->slot->port == NULL) {
        join->status = NETHERNET_STATUS_INVALID_STATE;
    } else if (listener->config.relay_only && !nethernet_session_port_relayed_candidate(join->slot->port, &relayed)) {
        join->status = NETHERNET_STATUS_UNREACHABLE;
    } else {
        join->status = nethernet_session_create(&setup, &session);
    }

    if (join->status == NETHERNET_STATUS_OK) {
        join->status = join_build_answer(join, session);

        if (join->status != NETHERNET_STATUS_OK) {
            nethernet_session_fail(session, NETHERNET_CLOSE_SIGNALING_FAILED);
        }
    } else {
        const nethernet_close_reason reason =
            join->status == NETHERNET_STATUS_UNREACHABLE ? NETHERNET_CLOSE_UNREACHABLE : NETHERNET_CLOSE_OVERLOADED;
        join_session_closed(join->slot, NULL, reason);

        if (join->events.on_closed != NULL) {
            join->events.on_closed(NULL, reason, join->events.user);
        }
    }

    (void)worker;
    join->task.run = join_respond;
    nethernet_worker_post(listener->slots[0].worker, &join->task);
}

static nethernet_status join_refresh_identity(nethernet_listener *listener)
{
    const int64_t now = join_unix_time();

    if (listener->identity_value != NULL && now < listener->identity_expires) {
        return NETHERNET_STATUS_OK;
    }

    size_t size = 0;
    const uint8_t *fingerprint = nethernet_certificate_fingerprint(listener->credentials->certificate);
    const nethernet_status status = nethernet_identity_create_host(
        listener->allocator, &listener->identity_key, fingerprint, listener->config.identity_domain, now,
        NETHERNET_LISTENER_IDENTITY_LIFETIME_S, (nethernet_text_output){.buffer = NULL, .capacity = 0, .size = &size});

    if (status != NETHERNET_STATUS_BUFFER_TOO_SMALL) {
        return status;
    }

    if (listener->identity_value != NULL) {
        nethernet_release(listener->allocator, listener->identity_value, listener->identity_capacity);
    }

    listener->identity_capacity = size + 1;
    listener->identity_value = nethernet_allocate(listener->allocator, listener->identity_capacity, 1);

    if (listener->identity_value == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    listener->identity_expires = now + (NETHERNET_LISTENER_IDENTITY_LIFETIME_S / 2);

    return nethernet_identity_create_host(listener->allocator, &listener->identity_key, fingerprint,
                                          listener->config.identity_domain, now, NETHERNET_LISTENER_IDENTITY_LIFETIME_S,
                                          (nethernet_text_output){
                                              .buffer = listener->identity_value,
                                              .capacity = listener->identity_capacity,
                                              .size = &size,
                                          });
}

static nethernet_listener_slot *join_least_loaded(const nethernet_listener *listener)
{
    nethernet_listener_slot *best = &listener->slots[0];

    for (uint32_t index = 1; index < listener->slot_count; ++index) {
        if (nethernet_atomic_u32_load(&listener->slots[index].sessions) < nethernet_atomic_u32_load(&best->sessions)) {
            best = &listener->slots[index];
        }
    }

    return best;
}

static const nethernet_jwk_set *join_service_keys(const nethernet_listener *listener)
{
    if (listener->service_keys != NULL) {
        return listener->service_keys;
    }

    return listener->key_cache != NULL ? nethernet_service_key_cache_keys(listener->key_cache) : NULL;
}

static const char *join_service_issuer(const nethernet_listener *listener)
{
    if (listener->config.service_issuer != NULL || listener->key_cache == NULL) {
        return listener->config.service_issuer;
    }

    return nethernet_service_key_cache_issuer(listener->key_cache);
}

/* A token signed by a key not held yet waits for a download, once, when the cache can run one. */
static bool join_may_wait(const nethernet_listener *listener)
{
    return listener->key_cache != NULL && listener->parked_count < NETHERNET_LISTENER_PARKED_LIMIT &&
           nethernet_service_key_cache_request_refresh(listener->key_cache);
}

/* The player joins without claims, as if it had sent no identity: the operator needs to know that it did. */
static void join_log_unchecked_identity(const nethernet_listener *listener, const nethernet_status status)
{
    nethernet_log_category *const category = nethernet_runtime_log_category(listener->runtime, NETHERNET_LOG_LISTENER);

    if (nethernet_log_enabled(category, NETHERNET_LOG_LEVEL_WARNING)) {
        NETHERNET_LOG_FIELDS(category, NETHERNET_LOG_LEVEL_WARNING, "player identity not checked",
                             NETHERNET_LOG_STRING(NETHERNET_FIELD_STATUS, nethernet_status_name(status)),
                             NETHERNET_LOG_BOOLEAN(NETHERNET_FIELD_SERVICE_KEYS, join_service_keys(listener) != NULL));
    }
}

static uint16_t join_verify_player(nethernet_listener *listener, const nethernet_sdp_description *offer,
                                   nethernet_join_request *join, char *claims, const bool may_wait)
{
    const bool required = listener->config.require_player_identity;

    if (offer->identity.data == NULL) {
        return required ? NETHERNET_HTTP_FORBIDDEN : 0;
    }

    size_t size = 0;
    nethernet_player_identity_kind kind = NETHERNET_PLAYER_IDENTITY_SELF_SIGNED;
    const nethernet_player_check check = {
        .service_keys = join_service_keys(listener),
        .issuer = join_service_issuer(listener),
        .audience = NETHERNET_IDENTITY_MULTIPLAYER_AUDIENCE,
        .now_seconds = join_unix_time(),
        .leeway_seconds = NETHERNET_LISTENER_CLOCK_LEEWAY_S,
        .service_only = required,
    };
    const nethernet_status status = nethernet_identity_verify_player(
        listener->allocator, offer->identity.data, offer->identity.size, offer->fingerprint, &check, &kind,
        (nethernet_text_output){.buffer = claims, .capacity = LISTENER_CLAIMS_LIMIT, .size = &size});

    if (status == NETHERNET_STATUS_OK) {
        join->player_verified = kind == NETHERNET_PLAYER_IDENTITY_SERVICE;
        join->player_claims = claims;
        join->player_claims_size = size;

        return required && !join->player_verified ? NETHERNET_HTTP_FORBIDDEN : 0;
    }

    if (status == NETHERNET_STATUS_WOULD_BLOCK && may_wait && join_may_wait(listener)) {
        return LISTENER_PARK;
    }

    if (status == NETHERNET_STATUS_WOULD_BLOCK || status == NETHERNET_STATUS_OUT_OF_MEMORY) {
        join_log_unchecked_identity(listener, status);

        return required ? NETHERNET_HTTP_SERVICE_UNAVAILABLE : 0;
    }

    return NETHERNET_HTTP_FORBIDDEN;
}

static listener_join_task *join_prepare(nethernet_listener *listener, const nethernet_listener_offer *offer)
{
    const nethernet_allocator *allocator = listener->allocator;
    listener_join_task *task = nethernet_allocate_zeroed(allocator, sizeof(*task), _Alignof(listener_join_task));

    if (task == NULL) {
        return NULL;
    }

    task->listener = listener;
    task->reply = offer->reply;
    (void)snprintf(task->network_id, sizeof(task->network_id), "%s", offer->network_id);
    task->offer_size = offer->sdp_size;
    task->offer = nethernet_allocate(allocator, offer->sdp_size, 1);
    task->identity_size = nethernet_bounded_length(listener->identity_value, NETHERNET_TEXT_LIMIT) + 1;
    task->identity = nethernet_allocate(allocator, task->identity_size, 1);
    nethernet_atomic_u32_fetch_add(&listener->references, 1);

    if (task->offer == NULL || task->identity == NULL) {
        join_task_free(task);

        return NULL;
    }

    memcpy(task->offer, offer->sdp, offer->sdp_size);
    memcpy(task->identity, listener->identity_value, task->identity_size);

    return task;
}

/* Counts an offer once and before any signature: only endpoint offers are parked, and one that comes back without
 * leave to wait was counted when it arrived. Returns false for an offer that is too many, already answered. */
static bool join_gate(nethernet_listener *listener, const nethernet_listener_offer *offer, const bool may_wait)
{
    const bool endpoint = offer->reply.form == NETHERNET_SIGNALING_ENDPOINT;

    if ((endpoint && !may_wait) ||
        nethernet_listener_gate_admit(&listener->gate, offer->reply.form, &offer->signaling_peer,
                                      nethernet_monotonic_clock_now_ms())) {
        return true;
    }

    /* A LAN source may be forged, and every answer of the Xbox form is a message of our own account: neither gets one,
     * or a flood would be sent on. */
    if (endpoint) {
        nethernet_listener_reply_refusal(listener, &offer->reply, NETHERNET_HTTP_TOO_MANY_REQUESTS);
    }

    return false;
}

uint16_t nethernet_listener_process_offer(nethernet_listener *listener, const nethernet_listener_offer *offer,
                                          const bool may_wait)
{
    if (!join_gate(listener, offer, may_wait)) {
        return 0;
    }

    char *claims = nethernet_allocate(listener->allocator, LISTENER_CLAIMS_LIMIT, 1);
    nethernet_sdp_description description;
    nethernet_join_request join = {
        .form = offer->reply.form,
        .network_id = offer->network_id,
        .signaling_peer = offer->signaling_peer,
    };

    if (claims == NULL ||
        nethernet_sdp_description_parse(offer->sdp, offer->sdp_size, &description) != NETHERNET_STATUS_OK) {
        nethernet_listener_reply_refusal(listener, &offer->reply,
                                         claims == NULL ? NETHERNET_HTTP_SERVICE_UNAVAILABLE
                                                        : NETHERNET_HTTP_BAD_REQUEST);

        if (claims != NULL) {
            nethernet_release(listener->allocator, claims, LISTENER_CLAIMS_LIMIT);
        }

        return 0;
    }

    uint16_t refusal = join_verify_player(listener, &description, &join, claims, may_wait);

    if (refusal == LISTENER_PARK) {
        nethernet_release(listener->allocator, claims, LISTENER_CLAIMS_LIMIT);

        return LISTENER_PARK;
    }

    nethernet_session_events events = {0};

    if (refusal == 0 && join_refresh_identity(listener) != NETHERNET_STATUS_OK) {
        refusal = NETHERNET_HTTP_INTERNAL_SERVER_ERROR;
    }

    if (refusal == 0 &&
        (listener->closing || nethernet_atomic_u32_load(&listener->sessions) >= listener->config.max_sessions)) {
        refusal = NETHERNET_HTTP_SERVICE_UNAVAILABLE;
    }

    if (refusal == 0 && !listener->events.on_join(listener, &join, &events, listener->events.user)) {
        refusal = NETHERNET_HTTP_FORBIDDEN;
    }

    listener_join_task *task = refusal == 0 ? join_prepare(listener, offer) : NULL;
    nethernet_release(listener->allocator, claims, LISTENER_CLAIMS_LIMIT);

    if (task == NULL) {
        nethernet_listener_reply_refusal(listener, &offer->reply,
                                         refusal != 0 ? refusal : NETHERNET_HTTP_SERVICE_UNAVAILABLE);

        /* The application accepted and expects the final callback of the session it described. */
        if (refusal == 0 && events.on_closed != NULL) {
            events.on_closed(NULL, NETHERNET_CLOSE_OVERLOADED, events.user);
        }

        return 0;
    }

    task->events = events;
    task->slot = join_least_loaded(listener);
    nethernet_atomic_u32_fetch_add(&task->slot->sessions, 1);
    nethernet_atomic_u32_fetch_add(&listener->sessions, 1);
    task->task.run = join_create_session;

    if (offer->reply.form != NETHERNET_SIGNALING_ENDPOINT) {
        nethernet_listener_conversation_begin(listener, offer->reply.peer, &offer->reply.peer_address,
                                              offer->reply.connection_id);
    }

    nethernet_worker_post(task->slot->worker, &task->task);

    return 0;
}

static void join_park(nethernet_listener *listener, nethernet_http_exchange *exchange,
                      const nethernet_http_message *request);

static void join_handle(nethernet_listener *listener, nethernet_http_exchange *exchange,
                        const nethernet_http_message *request, const bool may_wait)
{
    const nethernet_text_view path = nethernet_http_message_path(request);
    const nethernet_text_view id = {
        .data = path.data + NETHERNET_LITERAL_LENGTH(LISTENER_JOIN_PREFIX),
        .size = path.size - NETHERNET_LITERAL_LENGTH(LISTENER_JOIN_PREFIX),
    };
    char network_id[NETHERNET_SESSION_NETWORK_ID_LIMIT + 1];
    const nethernet_listener_offer offer = {
        .reply =
            {
                .form = NETHERNET_SIGNALING_ENDPOINT,
                .exchange = exchange,
                .peer_id = 0,
                .connection_id = 0,
                .peer_address = {0},
                .peer = {0},
            },
        .network_id = network_id,
        .sdp = (const char *)request->body,
        .sdp_size = request->body_size,
        .signaling_peer = nethernet_http_exchange_remote_address(exchange),
    };

    if (id.size == 0 || !nethernet_text_view_copy(id, network_id, sizeof(network_id))) {
        nethernet_http_exchange_respond(exchange, NETHERNET_HTTP_BAD_REQUEST, NULL, NULL, 0);

        return;
    }

    if (nethernet_listener_process_offer(listener, &offer, may_wait) == LISTENER_PARK) {
        join_park(listener, exchange, request);
    }
}

static void join_unlink_parked(nethernet_listener *listener, nethernet_listener_parked_join *parked)
{
    for (nethernet_listener_parked_join **link = &listener->parked; *link != NULL; link = &(*link)->next) {
        if (*link == parked) {
            *link = parked->next;
            --listener->parked_count;

            return;
        }
    }
}

static void join_parked_expired(nethernet_timer *timer, void *context)
{
    (void)timer;
    nethernet_listener_parked_join *parked = context;
    nethernet_listener *listener = parked->listener;
    join_unlink_parked(listener, parked);
    join_handle(listener, parked->exchange, parked->request, false);
    nethernet_release(listener->allocator, parked, sizeof(*parked));
}

static void join_park(nethernet_listener *listener, nethernet_http_exchange *exchange,
                      const nethernet_http_message *request)
{
    nethernet_listener_parked_join *parked =
        nethernet_allocate_zeroed(listener->allocator, sizeof(*parked), _Alignof(nethernet_listener_parked_join));

    if (parked == NULL) {
        join_handle(listener, exchange, request, false);

        return;
    }

    parked->listener = listener;
    parked->exchange = exchange;
    parked->request = request;
    parked->next = listener->parked;
    listener->parked = parked;
    ++listener->parked_count;
    nethernet_timer_init(&parked->timer, join_parked_expired, parked);
    nethernet_timer_wheel_arm(nethernet_worker_timers(listener->slots[0].worker), &parked->timer,
                              nethernet_monotonic_clock_now_ms() + NETHERNET_LISTENER_PARKED_WAIT_MS);
}

/* Takes the whole list first: handling a join may not add to it, since waiting is allowed once. */
static nethernet_listener_parked_join *join_take_parked(nethernet_listener *listener)
{
    nethernet_listener_parked_join *list = listener->parked;
    listener->parked = NULL;
    listener->parked_count = 0;

    for (nethernet_listener_parked_join *parked = list; parked != NULL; parked = parked->next) {
        nethernet_timer_wheel_cancel(nethernet_worker_timers(listener->slots[0].worker), &parked->timer);
    }

    return list;
}

void nethernet_listener_resume_parked(void *context)
{
    nethernet_listener *listener = context;
    nethernet_listener_parked_join *parked = join_take_parked(listener);

    while (parked != NULL) {
        nethernet_listener_parked_join *next = parked->next;
        join_handle(listener, parked->exchange, parked->request, false);
        nethernet_release(listener->allocator, parked, sizeof(*parked));
        parked = next;
    }
}

void nethernet_listener_refuse_parked(nethernet_listener *listener)
{
    nethernet_listener_parked_join *parked = join_take_parked(listener);

    while (parked != NULL) {
        nethernet_listener_parked_join *next = parked->next;
        nethernet_http_exchange_respond(parked->exchange, NETHERNET_HTTP_SERVICE_UNAVAILABLE, NULL, NULL, 0);
        nethernet_release(listener->allocator, parked, sizeof(*parked));
        parked = next;
    }
}

int nethernet_listener_refusal_error(const uint16_t code)
{
    if (code == NETHERNET_HTTP_BAD_REQUEST) {
        return NETHERNET_NEGOTIATION_ERROR_FAILED_TO_SET_REMOTE_DESCRIPTION;
    }

    return code == NETHERNET_HTTP_FORBIDDEN ? NETHERNET_NEGOTIATION_ERROR_INCOMING_CONNECTION_IGNORED
                       : NETHERNET_NEGOTIATION_ERROR_GENERIC_FAILURE;
}

void nethernet_listener_reply_answer(nethernet_listener *listener, const nethernet_listener_reply *reply,
                                     nethernet_session *session, const char *answer, const size_t answer_size,
                                     const char *candidates, const size_t candidates_size)
{
    if (reply->form == NETHERNET_SIGNALING_LAN) {
        nethernet_listener_lan_answer(listener, reply, session, answer, answer_size, candidates, candidates_size);
    } else if (reply->form == NETHERNET_SIGNALING_XBOX) {
        nethernet_listener_xbox_answer(listener, reply, session, answer, answer_size, candidates, candidates_size);
    } else {
        nethernet_http_exchange_respond(reply->exchange, NETHERNET_HTTP_OK, NETHERNET_ENDPOINT_MEDIA_SDP, answer,
                                        answer_size);
    }
}

/* Without this record the operator cannot tell a refused player from one that never arrived. */
static void join_log_refusal(const nethernet_listener *listener, const nethernet_listener_reply *reply,
                             const uint16_t code)
{
    nethernet_log_category *const category = nethernet_runtime_log_category(listener->runtime, NETHERNET_LOG_LISTENER);
    char peer[NETHERNET_ADDRESS_TEXT_CAPACITY];

    if (!nethernet_log_enabled(category, NETHERNET_LOG_LEVEL_INFO)) {
        return;
    }

    const nethernet_address address = reply->form == NETHERNET_SIGNALING_ENDPOINT
                                          ? nethernet_http_exchange_remote_address(reply->exchange)
                                          : reply->peer_address;
    (void)nethernet_address_format(&address, peer, sizeof(peer));
    NETHERNET_LOG_FIELDS(category, NETHERNET_LOG_LEVEL_INFO, "join refused",
                         NETHERNET_LOG_STRING(NETHERNET_FIELD_PEER, peer),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_CODE, code));
}

void nethernet_listener_reply_refusal(nethernet_listener *listener, const nethernet_listener_reply *reply,
                                      const uint16_t code)
{
    join_log_refusal(listener, reply, code);

    if (reply->form == NETHERNET_SIGNALING_LAN) {
        nethernet_listener_lan_refuse(listener, reply, code);
    } else if (reply->form == NETHERNET_SIGNALING_XBOX) {
        nethernet_listener_xbox_refuse(listener, reply, code);
    } else {
        nethernet_http_exchange_respond(reply->exchange, code, NULL, NULL, 0);
    }
}

void nethernet_listener_handle_request(void *context, nethernet_http_exchange *exchange,
                                       const nethernet_http_message *request)
{
    nethernet_listener *listener = context;
    /* The game sends its version, protocol and platform as a query. */
    const nethernet_text_view path = nethernet_http_message_path(request);
    const bool join_path =
        path.size > NETHERNET_LITERAL_LENGTH(LISTENER_JOIN_PREFIX) &&
        memcmp(path.data, LISTENER_JOIN_PREFIX, NETHERNET_LITERAL_LENGTH(LISTENER_JOIN_PREFIX)) == 0;

    if (nethernet_text_view_equals(path, NETHERNET_ENDPOINT_PATH_JOIN) ||
        nethernet_text_view_equals(path, LISTENER_JOIN_PREFIX)) {
        char body[LISTENER_ANNOUNCEMENT_LIMIT];
        size_t size = 0;

        if (!nethernet_text_view_equals(request->method, NETHERNET_HTTP_METHOD_GET)) {
            nethernet_http_exchange_respond(exchange, NETHERNET_HTTP_METHOD_NOT_ALLOWED, NULL, NULL, 0);
        } else if (nethernet_endpoint_announcement_write(&listener->announcement,
                                                         !listener->config.require_player_identity, body, sizeof(body),
                                                         &size) == NETHERNET_STATUS_OK) {
            nethernet_http_exchange_respond(exchange, NETHERNET_HTTP_OK, NETHERNET_HTTP_MEDIA_JSON, body, size);
        } else {
            nethernet_http_exchange_respond(exchange, NETHERNET_HTTP_INTERNAL_SERVER_ERROR, NULL, NULL, 0);
        }

        return;
    }

    if (!join_path) {
        nethernet_http_exchange_respond(exchange, NETHERNET_HTTP_NOT_FOUND, NULL, NULL, 0);
    } else if (!nethernet_text_view_equals(request->method, NETHERNET_HTTP_METHOD_POST)) {
        nethernet_http_exchange_respond(exchange, NETHERNET_HTTP_METHOD_NOT_ALLOWED, NULL, NULL, 0);
    } else {
        join_handle(listener, exchange, request, true);
    }
}
