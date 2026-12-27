/*
 * Copyright 2026 https://github.com/BetterAltayBedrock by JoseLuisHD
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/**
 * @file endpoint_dial.c
 * @brief Client side of endpoint signaling: offer over HTTP or HTTPS, verified answer, and the announcement query.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdio.h>
#include <string.h>

#include "nethernet/close_reason.h"
#include "nethernet/dial.h"
#include "api/dial/dial_relay.h"
#include "api/dial/player_identity.h"
#include "api/session/session_control.h"
#include "core/base/container_of.h"
#include "core/concurrency/atomic.h"
#include "core/encoding/bounded_text.h"
#include "core/encoding/decimal_text.h"
#include "core/log/log_fields.h"
#include "core/memory/allocation.h"
#include "platform/runtime/runtime_access.h"
#include "platform/runtime/worker.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/random.h"
#include "security/crypto/secure_zero.h"
#include "security/crypto/text_copy.h"
#include "security/identity/identity_assertion.h"
#include "signaling/endpoint/endpoint_announcement.h"
#include "signaling/endpoint/endpoint_names.h"
#include "transport/sdp/sdp_description.h"
#include "web/http/http_client.h"
#include "web/http/http_names.h"

#define DIAL_HOST_LIMIT           255u
#define ENDPOINT_QUERY_TIMEOUT_MS 10000u
#define DIAL_RESPONSE_LIMIT       (256u * 1024u)

/** @brief Identity an endpoint dial shows to the host. */
typedef struct dial_identity {
    char domain[DIAL_HOST_LIMIT + 1];         /**< Copy of the player domain. */
    uint8_t key[NETHERNET_IDENTITY_KEY_SIZE]; /**< Copy of the player key. */
    bool has_key;                             /**< The application gave a player key. */
    char *token;                              /**< Copy of the player token, or null. */
} dial_identity;

/** @brief Consumer of the announcement a query reads. */
typedef struct dial_query {
    nethernet_announcement_function callback; /**< Consumer, or null for a dial. */
    void *user;                               /**< Argument of @c callback. */
} dial_query;

/** @brief Dial travelling to its worker; owns copies of every input. */
typedef struct dial_job {
    nethernet_worker_task task;                              /**< Queue entry; first member. */
    const nethernet_allocator *allocator;                    /**< Provider. */
    nethernet_worker *worker;                                /**< Worker of the session. */
    nethernet_runtime *runtime;                              /**< Runtime of the dial. */
    nethernet_dial_relay relay;                              /**< TURN settings. */
    nethernet_endpoint_dial_config config;                   /**< Settings with pointers into this job. */
    char host[DIAL_HOST_LIMIT + 1];                          /**< Copy of the host. */
    char network_id[NETHERNET_SESSION_NETWORK_ID_LIMIT + 1]; /**< Network ID. */
    char *anchors;                                           /**< Copy of the trusted authorities, or null. */
    bool https;                                              /**< Signaling runs over HTTPS. */
    nethernet_session_credentials *credentials;              /**< DTLS credentials of the session. */
    nethernet_session_port *port;                            /**< UDP port of the session. */
    nethernet_tls_profile *tls;                              /**< HTTPS profile, or null. */
    nethernet_session *session;                              /**< Session being negotiated. */
    char *offer;                                             /**< Offer text. */
    size_t offer_size;                                       /**< Its size. */
    dial_identity identity;                                  /**< Identity shown to the host. */
    dial_query query;                                        /**< Set for a query instead of a dial. */
} dial_job;

static nethernet_atomic_u32 dial_rotation;

static void dial_job_free(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    dial_job *job = NETHERNET_CONTAINER_OF(task, dial_job, task);
    const nethernet_allocator *allocator = job->allocator;
    nethernet_dial_relay_clear(&job->relay);
    nethernet_session_port_release(job->port);
    nethernet_session_credentials_release(job->credentials);
    nethernet_tls_profile_destroy(job->tls);
    nethernet_text_release(allocator, job->identity.token);
    nethernet_text_release(allocator, job->anchors);

    if (job->offer != NULL) {
        nethernet_release(allocator, job->offer, job->offer_size + 1);
    }

    if (job->session != NULL) {
        nethernet_session_release(job->session);
    }

    nethernet_secure_zero(job->identity.key, sizeof(job->identity.key));
    nethernet_release(allocator, job, sizeof(*job));
}

/* Frees the job after the current dispatch, once the HTTP connection let go of the TLS profile. */
static void dial_finish(dial_job *job)
{
    job->task.run = dial_job_free;
    nethernet_worker_post(job->worker, &job->task);
}

static void dial_fail(dial_job *job, const nethernet_close_reason reason)
{
    if (job->session != NULL) {
        nethernet_session_fail(job->session, reason);
    } else {
        NETHERNET_LOG_FIELDS(nethernet_worker_log_category(job->worker, NETHERNET_LOG_DIAL),
                             NETHERNET_LOG_LEVEL_WARNING, "dial failed before a session existed",
                             NETHERNET_LOG_STRING(NETHERNET_FIELD_REASON, nethernet_close_reason_name(reason)));

        if (job->config.events.on_closed != NULL) {
            job->config.events.on_closed(NULL, reason, job->config.events.user);
        }
    }

    dial_finish(job);
}

static nethernet_close_reason dial_check_answer(const dial_job *job, const nethernet_http_message *response)
{
    nethernet_sdp_description answer;
    uint8_t thumbprint[NETHERNET_SHA256_SIZE];

    if (!nethernet_http_status_is_success(response->status) ||
        nethernet_sdp_description_parse((const char *)response->body, response->body_size, &answer) !=
        NETHERNET_STATUS_OK) {
        return NETHERNET_CLOSE_SIGNALING_FAILED;
    }

    if (answer.identity.data == NULL ||
        nethernet_identity_verify_host(job->allocator, answer.identity.data, answer.identity.size, answer.fingerprint,
                                       thumbprint) != NETHERNET_STATUS_OK) {
        return NETHERNET_CLOSE_IDENTITY_REJECTED;
    }

    if (!job->config.https && job->config.trust_host != NULL &&
        !job->config.trust_host(thumbprint, job->host, job->config.trust_user)) {
        return NETHERNET_CLOSE_IDENTITY_REJECTED;
    }

    return nethernet_session_apply_remote(job->session, (const char *)response->body, response->body_size) ==
                   NETHERNET_STATUS_OK
               ? NETHERNET_CLOSE_LOCAL
               : NETHERNET_CLOSE_SIGNALING_FAILED;
}

static void dial_on_answer(void *context, const nethernet_status status, const nethernet_http_message *response)
{
    dial_job *job = context;
    const nethernet_close_reason outcome =
        status == NETHERNET_STATUS_OK ? dial_check_answer(job, response) : NETHERNET_CLOSE_SIGNALING_FAILED;

    if (outcome != NETHERNET_CLOSE_LOCAL) {
        dial_fail(job, outcome);
    } else {
        dial_finish(job);
    }
}

static nethernet_status dial_build_offer(dial_job *job)
{
    char *identity = NULL;
    size_t identity_size = 0;
    nethernet_status status = nethernet_player_identity_build(
        job->allocator, job->identity.token, job->identity.has_key ? job->identity.key : NULL, job->identity.domain,
        nethernet_certificate_fingerprint(job->credentials->certificate), &identity, &identity_size);
    size_t size = 0;

    const nethernet_session_description description = {.identity = identity, .trickle = false};

    if (status == NETHERNET_STATUS_OK) {
        (void)nethernet_session_describe(job->session, &description, NULL, 0, &size);
        job->offer = nethernet_allocate(job->allocator, size + 1, 1);
        status = job->offer == NULL
                     ? NETHERNET_STATUS_OUT_OF_MEMORY
                     : nethernet_session_describe(job->session, &description, job->offer, size + 1, &job->offer_size);
    }

    nethernet_player_identity_release(job->allocator, identity, identity_size);

    return status;
}

static nethernet_status dial_prepare_transport(dial_job *job)
{
    if (job->https) {
        const nethernet_status status = nethernet_tls_profile_create_client(
            job->allocator, job->anchors,
            job->anchors != NULL ? nethernet_bounded_length(job->anchors, NETHERNET_PEM_TEXT_LIMIT) : 0, &job->tls);

        if (status != NETHERNET_STATUS_OK) {
            return status;
        }
    }

    return NETHERNET_STATUS_OK;
}

static nethernet_status dial_request(dial_job *job, const char *method, const char *target, const char *content_type,
                                     const void *body, const size_t body_size,
                                     const nethernet_http_response_handler handler)
{
    const nethernet_http_request_setup setup = {
        .remote = job->config.server_address,
        .host = job->host,
        .tls = job->tls,
        .method = method,
        .target = target,
        .content_type = content_type,
        .body = body,
        .body_size = body_size,
        .response_limit = DIAL_RESPONSE_LIMIT,
        .timeout_ms = job->config.signaling_timeout_ms,
    };
    nethernet_http_request *request = NULL;

    return nethernet_http_request_start(job->worker, job->allocator, &setup, handler, job, &request);
}

static void dial_offer(dial_job *job)
{
    const nethernet_session_setup setup = {
        .port = job->port,
        .credentials = job->credentials,
        .offerer = true,
        .form = NETHERNET_SIGNALING_ENDPOINT,
        .network_id = job->network_id,
        .limits = &job->config.limits,
        .events = &job->config.events,
        .observer = {.on_closed = NULL, .context = NULL},
        .relay_only = job->relay.relay_only,
    };
    nethernet_status status = nethernet_session_create(&setup, &job->session);

    if (status == NETHERNET_STATUS_OK) {
        nethernet_session_retain(job->session);
        status = dial_prepare_transport(job);
    }

    if (status == NETHERNET_STATUS_OK) {
        status = dial_build_offer(job);
    }

    char target[sizeof(NETHERNET_ENDPOINT_PATH_JOIN "/") + NETHERNET_SESSION_NETWORK_ID_LIMIT];
    (void)snprintf(target, sizeof(target), NETHERNET_ENDPOINT_PATH_JOIN "/%s", job->network_id);

    if (status == NETHERNET_STATUS_OK) {
        status = dial_request(job, NETHERNET_HTTP_METHOD_POST, target, NETHERNET_ENDPOINT_MEDIA_SDP, job->offer,
                              job->offer_size, dial_on_answer);
    }

    if (status != NETHERNET_STATUS_OK) {
        dial_fail(job, NETHERNET_CLOSE_SIGNALING_FAILED);
    }
}

/* The offer carries every candidate, so it waits for the relayed one when TURN servers are configured. */
static void dial_relay_ready(void *context, const bool relayed)
{
    dial_job *job = context;

    if (job->relay.relay_only && !relayed) {
        dial_fail(job, NETHERNET_CLOSE_UNREACHABLE);

        return;
    }

    dial_offer(job);
}

static void dial_start(nethernet_worker_task *task, nethernet_worker *worker)
{
    dial_job *job = NETHERNET_CONTAINER_OF(task, dial_job, task);
    nethernet_status status = nethernet_session_credentials_create(job->allocator, &job->credentials);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_session_port_open(worker, job->allocator, &job->config.local_address, NULL, 0, &job->port);
    }

    if (status != NETHERNET_STATUS_OK) {
        dial_fail(job, NETHERNET_CLOSE_SIGNALING_FAILED);

        return;
    }

    if (job->relay.count == 0) {
        dial_offer(job);

        return;
    }

    const uint64_t wait_ms = job->config.signaling_timeout_ms < NETHERNET_DIAL_RELAY_WAIT_MS
                                 ? job->config.signaling_timeout_ms
                                 : NETHERNET_DIAL_RELAY_WAIT_MS;
    nethernet_dial_relay_attach(&job->relay, job->runtime, job->port);
    nethernet_dial_relay_wait(&job->relay, job->port, worker, wait_ms, dial_relay_ready, job);
}

/* Creates the job of a dial or a query with its own copies of the host and the authorities. */
static nethernet_status dial_job_create(nethernet_runtime *runtime, const nethernet_address *server, const char *host,
                                        const bool https, const char *anchors, dial_job **out_job)
{
    const nethernet_allocator *allocator = nethernet_runtime_allocator(runtime);
    size_t host_size = 0;
    *out_job = NULL;

    if (host == NULL || !nethernet_bounded_measure(host, DIAL_HOST_LIMIT, &host_size)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    dial_job *job = nethernet_allocate_zeroed(allocator, sizeof(*job), _Alignof(dial_job));

    if (job == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    const nethernet_status status = nethernet_text_duplicate(allocator, anchors, NETHERNET_PEM_TEXT_LIMIT,
                                                             &job->anchors);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_release(allocator, job, sizeof(*job));

        return status;
    }

    job->allocator = allocator;
    job->runtime = runtime;
    const uint32_t index = nethernet_atomic_u32_fetch_add(&dial_rotation, 1) % nethernet_runtime_loop_count(runtime);
    job->worker = nethernet_runtime_worker_at(runtime, index);
    job->config.server_address = *server;
    memcpy(job->host, host, host_size + 1);
    job->https = https;
    *out_job = job;

    return NETHERNET_STATUS_OK;
}

void nethernet_endpoint_dial_config_init(nethernet_endpoint_dial_config *config)
{
    if (config == NULL) {
        return;
    }

    memset(config, 0, sizeof(*config));
    config->local_address = (nethernet_address){.family = NETHERNET_ADDRESS_IPV4};
    config->signaling_timeout_ms = 10000;
    config->player_domain = NETHERNET_IDENTITY_OFFLINE_DOMAIN;
    nethernet_session_limits_init(&config->limits);
}

static bool dial_config_valid(const nethernet_endpoint_dial_config *config)
{
    const bool identity = config->player_token == NULL ||
                          (config->player_key != NULL && config->player_domain != NULL &&
                           nethernet_bounded_length(config->player_domain, NETHERNET_TEXT_LIMIT) <= DIAL_HOST_LIMIT &&
                           nethernet_bounded_length(config->player_token, NETHERNET_TEXT_LIMIT) <
                           NETHERNET_IDENTITY_TEXT_LIMIT);

    return identity &&
           (config->network_id == NULL ||
            (nethernet_bounded_length(config->network_id, NETHERNET_TEXT_LIMIT) > 0 &&
             nethernet_bounded_length(config->network_id, NETHERNET_TEXT_LIMIT) <= NETHERNET_SESSION_NETWORK_ID_LIMIT &&
             strchr(config->network_id, '/') == NULL));
}

/* Copies the network ID and the player identity of the settings, which dial_config_valid() measured. */
static nethernet_status dial_copy_identity(dial_job *job, const nethernet_endpoint_dial_config *config)
{
    if (config->network_id != NULL) {
        (void)snprintf(job->network_id, sizeof(job->network_id), "%s", config->network_id);
    } else {
        /* A process that only dials has not prepared the crypto library through a listener or an account. */
        uint64_t random = 0;
        nethernet_status status = nethernet_crypto_library_acquire();

        if (status == NETHERNET_STATUS_OK) {
            status = nethernet_random_u64(&random);
        }

        if (status != NETHERNET_STATUS_OK) {
            return status;
        }

        job->network_id[nethernet_decimal_format_u64(random, job->network_id, NETHERNET_SESSION_NETWORK_ID_LIMIT)] =
            '\0';
    }

    if (config->player_key != NULL) {
        memcpy(job->identity.key, config->player_key, NETHERNET_IDENTITY_KEY_SIZE);
        job->identity.has_key = true;
    }

    if (config->player_token == NULL) {
        return NETHERNET_STATUS_OK;
    }

    (void)snprintf(job->identity.domain, sizeof(job->identity.domain), "%s", config->player_domain);

    return nethernet_text_duplicate(job->allocator, config->player_token, NETHERNET_IDENTITY_TEXT_LIMIT,
                                    &job->identity.token);
}

nethernet_status nethernet_endpoint_dial(nethernet_runtime *runtime, const nethernet_endpoint_dial_config *config)
{
    if (runtime == NULL || config == NULL || !dial_config_valid(config)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    dial_job *job = NULL;
    nethernet_status status =
        dial_job_create(runtime, &config->server_address, config->host, config->https, config->tls_anchors_pem, &job);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    job->config = *config;
    job->config.host = job->host;
    job->config.turn_servers = NULL;
    status = nethernet_dial_relay_copy(&job->relay, job->allocator, config->turn_servers, config->turn_server_count,
                                       config->relay_only, false);

    if (status == NETHERNET_STATUS_OK) {
        status = dial_copy_identity(job, config);
    }

    if (status != NETHERNET_STATUS_OK) {
        dial_job_free(&job->task, job->worker);

        return status;
    }

    job->task.run = dial_start;
    nethernet_worker_post(job->worker, &job->task);

    return NETHERNET_STATUS_OK;
}

static void query_on_response(void *context, nethernet_status status, const nethernet_http_message *response)
{
    dial_job *job = context;
    nethernet_endpoint_announcement announcement = {0};

    if (status == NETHERNET_STATUS_OK && !nethernet_http_status_is_success(response->status)) {
        status = NETHERNET_STATUS_SIGNALING_FAILED;
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_endpoint_announcement_read((const char *)response->body, response->body_size, &announcement);
    }

    const nethernet_announcement view = nethernet_endpoint_announcement_view(&announcement);
    job->query.callback(status, status == NETHERNET_STATUS_OK ? &view : NULL, job->query.user);
    dial_finish(job);
}

static void query_start(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    dial_job *job = NETHERNET_CONTAINER_OF(task, dial_job, task);
    nethernet_status status = dial_prepare_transport(job);

    if (status == NETHERNET_STATUS_OK) {
        status = dial_request(job, NETHERNET_HTTP_METHOD_GET, NETHERNET_ENDPOINT_PATH_JOIN, NULL, NULL, 0,
                              query_on_response);
    }

    if (status != NETHERNET_STATUS_OK) {
        job->query.callback(status, NULL, job->query.user);
        dial_finish(job);
    }
}

void nethernet_endpoint_query_config_init(nethernet_endpoint_query_config *config)
{
    if (config == NULL) {
        return;
    }

    memset(config, 0, sizeof(*config));
    config->server_address = (nethernet_address){.family = NETHERNET_ADDRESS_IPV4};
    config->timeout_ms = ENDPOINT_QUERY_TIMEOUT_MS;
}

nethernet_status nethernet_endpoint_query(nethernet_runtime *runtime, const nethernet_endpoint_query_config *config,
                                          const nethernet_announcement_function callback, void *user)
{
    if (runtime == NULL || config == NULL || config->host == NULL || config->timeout_ms == 0 || callback == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    dial_job *job = NULL;
    const nethernet_status status =
        dial_job_create(runtime, &config->server_address, config->host, config->https, config->tls_anchors_pem, &job);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    job->config.signaling_timeout_ms = config->timeout_ms;
    job->query.callback = callback;
    job->query.user = user;
    job->task.run = query_start;
    nethernet_worker_post(job->worker, &job->task);

    return NETHERNET_STATUS_OK;
}
