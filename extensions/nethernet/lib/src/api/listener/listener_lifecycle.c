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
 * @file listener_lifecycle.c
 * @brief Listener start and shutdown across the workers of the runtime.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "api/listener/listener_record.h"
#include "api/session/session_control.h"
#include "core/base/container_of.h"
#include "core/encoding/bounded_text.h"
#include "core/log/log_fields.h"
#include "platform/runtime/runtime_access.h"
#include "platform/runtime/worker.h"

static void lifecycle_log_start(const nethernet_listener *listener, const nethernet_status status)
{
    const nethernet_log_field fields[] = {
        NETHERNET_LOG_STRING(NETHERNET_FIELD_STATUS, nethernet_status_name(status)),
        NETHERNET_LOG_BOOLEAN(NETHERNET_FIELD_ENDPOINT, listener->config.serve_endpoint),
        NETHERNET_LOG_BOOLEAN(NETHERNET_FIELD_LAN, listener->config.serve_lan),
        NETHERNET_LOG_BOOLEAN(NETHERNET_FIELD_XBOX, listener->config.serve_xbox),
    };
    const bool started = status == NETHERNET_STATUS_OK;

    nethernet_log_write(nethernet_runtime_log_category(listener->runtime, NETHERNET_LOG_LISTENER),
                        started ? NETHERNET_LOG_LEVEL_INFO : NETHERNET_LOG_LEVEL_ERROR,
                        started ? NETHERNET_LOG_TEXT_LITERAL("listener started")
                                : NETHERNET_LOG_TEXT_LITERAL("listener failed to start"),
                        fields, sizeof(fields) / sizeof(fields[0]));
}

static void lifecycle_finish_close(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    nethernet_listener *listener = NETHERNET_CONTAINER_OF(task, nethernet_listener, finish_close_task);

    NETHERNET_LOG_MESSAGE(nethernet_runtime_log_category(listener->runtime, NETHERNET_LOG_LISTENER),
                          NETHERNET_LOG_LEVEL_INFO, "listener closed");

    if (listener->events.on_closed != NULL) {
        listener->events.on_closed(listener, listener->events.user);
    }

    nethernet_listener_release(listener);
}

static void lifecycle_slot_done(nethernet_listener *listener, nethernet_worker_task *next,
                                void (*run)(nethernet_worker_task *, nethernet_worker *))
{
    if (nethernet_atomic_u32_fetch_sub(&listener->pending, 1) == 1) {
        next->run = run;
        nethernet_worker_post(listener->slots[0].worker, next);
    }
}

static void lifecycle_fail_session(void *endpoint_context, void *context)
{
    (void)context;
    nethernet_session_fail(endpoint_context, NETHERNET_CLOSE_RUNTIME_SHUTDOWN);
}

static void lifecycle_stop_slot(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    nethernet_listener_slot *slot = NETHERNET_CONTAINER_OF(task, nethernet_listener_slot, stop_task);

    if (slot->port != NULL) {
        nethernet_session_port_for_each(slot->port, lifecycle_fail_session, NULL);
        nethernet_session_port_release(slot->port);
        slot->port = NULL;
    }

    lifecycle_slot_done(slot->listener, &slot->listener->finish_close_task, lifecycle_finish_close);
}

void nethernet_listener_begin_close(nethernet_listener *listener)
{
    if (listener->closing) {
        return;
    }

    listener->closing = true;
    nethernet_listener_refuse_parked(listener);
    nethernet_listener_lan_close(listener);
    nethernet_listener_xbox_close(listener);
    nethernet_listener_conversations_close(listener);
    nethernet_service_key_cache_destroy(listener->key_cache);
    listener->key_cache = NULL;
    nethernet_http_server_close(listener->http);
    listener->http = NULL;
    nethernet_atomic_u32_store(&listener->pending, listener->slot_count);

    for (uint32_t index = 0; index < listener->slot_count; ++index) {
        nethernet_listener_slot *slot = &listener->slots[index];
        slot->stop_task.run = lifecycle_stop_slot;
        nethernet_worker_post(slot->worker, &slot->stop_task);
    }
}

/* Downloads of the service keys are an addition: a failure leaves joins unverified, it does not stop the listener. */
static void lifecycle_start_key_downloads(nethernet_listener *listener, nethernet_worker *worker)
{
    const nethernet_listener_config *config = &listener->config;

    if (!config->download_service_keys || listener->service_keys != NULL) {
        return;
    }

    const char *anchors = config->trust_anchors_pem;
    nethernet_status status = nethernet_tls_profile_create_client(
        listener->allocator, anchors, anchors != NULL ? nethernet_bounded_length(anchors, NETHERNET_PEM_TEXT_LIMIT) : 0,
        &listener->service_tls);
    const nethernet_service_key_cache_config cache = {
        .resolver = nethernet_runtime_name_resolver(listener->runtime),
        .tls = listener->service_tls,
        .discovery_url = config->service_discovery_url,
        .issuer = config->service_issuer,
        .refresh_ms = config->service_keys_refresh_ms,
    };

    if (status == NETHERNET_STATUS_OK) {
        status = cache.resolver == NULL ? NETHERNET_STATUS_SYSTEM_FAILURE
                                        : nethernet_service_key_cache_create(worker, listener->allocator, &cache,
                                                                             nethernet_listener_resume_parked, listener,
                                                                             &listener->key_cache);
    }

    if (status != NETHERNET_STATUS_OK) {
        NETHERNET_LOG_FIELDS(nethernet_runtime_log_category(listener->runtime, NETHERNET_LOG_LISTENER),
                             NETHERNET_LOG_LEVEL_WARNING,
                             "service keys cannot be downloaded; player identities stay unverified",
                             NETHERNET_LOG_STRING(NETHERNET_FIELD_STATUS, nethernet_status_name(status)));
    }
}

static void lifecycle_finish_start(nethernet_worker_task *task, nethernet_worker *worker)
{
    nethernet_listener *listener = NETHERNET_CONTAINER_OF(task, nethernet_listener, finish_start_task);
    nethernet_status status = NETHERNET_STATUS_OK;

    for (uint32_t index = 0; index < listener->slot_count && status == NETHERNET_STATUS_OK; ++index) {
        status = listener->slots[index].start_status;
    }

    if (status == NETHERNET_STATUS_OK && nethernet_atomic_u32_load(&listener->close_requested) != 0) {
        status = NETHERNET_STATUS_CLOSED;
    }

    if (status == NETHERNET_STATUS_OK && listener->config.serve_endpoint) {
        const nethernet_http_server_config config = {
            .bind_address = listener->config.endpoint_address,
            .tls = listener->tls,
            .request_limit = NETHERNET_LISTENER_HTTP_REQUEST_LIMIT,
            .request_timeout_ms = NETHERNET_LISTENER_HTTP_REQUEST_TIMEOUT_MS,
            .connection_limit = NETHERNET_LISTENER_HTTP_CONNECTION_LIMIT,
            .connections_per_address = NETHERNET_LISTENER_HTTP_CONNECTIONS_PER_ADDRESS,
        };
        status = nethernet_http_server_open(worker, listener->allocator, &config, nethernet_listener_handle_request,
                                            listener, &listener->http);

        if (status == NETHERNET_STATUS_OK) {
            listener->endpoint_address = nethernet_http_server_local_address(listener->http);
            nethernet_atomic_u64_store(&listener->endpoint_local, listener->endpoint_address.port);
        }
    }

    if (status == NETHERNET_STATUS_OK && listener->config.serve_lan) {
        status = nethernet_listener_lan_open(listener, worker);
    }

    if (status == NETHERNET_STATUS_OK && listener->config.serve_xbox) {
        status = nethernet_listener_xbox_open(listener);
    }

    if (status == NETHERNET_STATUS_OK) {
        listener->started = true;
        lifecycle_start_key_downloads(listener, worker);
    }

    lifecycle_log_start(listener, status);

    if (listener->events.on_ready != NULL) {
        listener->events.on_ready(listener, status, listener->events.user);
    }

    if (status != NETHERNET_STATUS_OK || nethernet_atomic_u32_load(&listener->close_requested) != 0) {
        nethernet_listener_begin_close(listener);
    }
}

static void lifecycle_start_slot(nethernet_worker_task *task, nethernet_worker *worker)
{
    nethernet_listener_slot *slot = NETHERNET_CONTAINER_OF(task, nethernet_listener_slot, start_task);
    nethernet_listener *listener = slot->listener;
    nethernet_address bind = listener->config.session_address;

    if (bind.port != 0) {
        bind.port = (uint16_t)(bind.port + slot->index);
    }

    slot->start_status = nethernet_session_port_open(worker, listener->allocator, &bind, listener->public_addresses,
                                                     listener->config.public_address_count, &slot->port);

    if (slot->start_status == NETHERNET_STATUS_OK) {
        nethernet_listener_servers_start_slot(listener, slot);
    }

    lifecycle_slot_done(listener, &listener->finish_start_task, lifecycle_finish_start);
}

void nethernet_listener_begin_start(nethernet_listener *listener)
{
    nethernet_atomic_u32_store(&listener->pending, listener->slot_count);

    for (uint32_t index = 0; index < listener->slot_count; ++index) {
        nethernet_listener_slot *slot = &listener->slots[index];
        slot->listener = listener;
        slot->index = index;
        slot->worker = nethernet_runtime_worker_at(listener->runtime, index);
        slot->start_task.run = lifecycle_start_slot;
    }

    for (uint32_t index = 0; index < listener->slot_count; ++index) {
        nethernet_worker_post(listener->slots[index].worker, &listener->slots[index].start_task);
    }
}
