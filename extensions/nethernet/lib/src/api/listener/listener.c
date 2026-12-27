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
 * @file listener.c
 * @brief Public listener operations: creation, closing, announcement updates and identity keys.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "api/listener/listener_record.h"
#include "core/base/container_of.h"
#include "core/encoding/bounded_text.h"
#include "core/json/json_writer.h"
#include "core/memory/allocation.h"
#include "platform/runtime/runtime_access.h"
#include "platform/runtime/worker.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/digest.h"
#include "security/crypto/random.h"
#include "security/crypto/secure_zero.h"
#include "security/crypto/text_copy.h"
#include "security/jose/jwk.h"
#include "signaling/authorization/openid_configuration.h"
#include "signaling/endpoint/endpoint_names.h"
#include "signaling/lan/lan_signaling.h"
#include "signaling/xbox/account/xbox_account_record.h"
#include "web/http/http_url.h"

#define LISTENER_VALUE_SELF "self"

/** @brief Announcement update posted to the first worker. */
typedef struct listener_announcement_task {
    nethernet_worker_task task;                   /**< Queue entry; first member. */
    nethernet_listener *listener;                 /**< Target; holds a reference. */
    nethernet_endpoint_announcement announcement; /**< New values. */
} listener_announcement_task;

void nethernet_listener_config_init(nethernet_listener_config *config)
{
    if (config == NULL) {
        return;
    }

    memset(config, 0, sizeof(*config));
    config->session_address = (nethernet_address){.family = NETHERNET_ADDRESS_IPV4};
    config->serve_endpoint = true;
    config->endpoint_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = NETHERNET_ENDPOINT_DEFAULT_PORT};
    config->lan_address = (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = NETHERNET_LAN_DEFAULT_PORT};
    config->max_sessions = 4096;
    config->offer_rate_per_address = NETHERNET_LISTENER_OFFER_RATE_PER_ADDRESS;
    config->offer_rate_total = NETHERNET_LISTENER_OFFER_RATE_TOTAL;
    config->identity_domain = LISTENER_VALUE_SELF;
    config->download_service_keys = true;
    config->service_discovery_url = NETHERNET_SERVICE_DISCOVERY_URL;
    config->service_keys_refresh_ms = 30u * 60u * 1000u;
    nethernet_session_limits_init(&config->limits);
}

static void listener_free_text(const nethernet_allocator *allocator, const char *text)
{
    nethernet_text_release(allocator, (char *)(uintptr_t)text);
}

/* Copies one string of the settings; a failure is kept in @p status for the caller to report. */
static const char *listener_copy_text(const nethernet_allocator *allocator, const char *text, const size_t limit,
                                      nethernet_status *status)
{
    char *copy = NULL;
    const nethernet_status copied = nethernet_text_duplicate(allocator, text, limit, &copy);

    if (copied != NETHERNET_STATUS_OK && *status == NETHERNET_STATUS_OK) {
        *status = copied;
    }

    return copy;
}

static void listener_free(nethernet_listener *listener)
{
    const nethernet_allocator *allocator = listener->allocator;

    listener_free_text(allocator, listener->config.identity_domain);
    listener_free_text(allocator, listener->config.service_discovery_url);
    listener_free_text(allocator, listener->config.service_issuer);
    listener_free_text(allocator, listener->config.trust_anchors_pem);
    nethernet_tls_profile_destroy(listener->tls);
    nethernet_tls_profile_destroy(listener->service_tls);

    if (listener->config.xbox_account != NULL) {
        nethernet_xbox_account_release(listener->config.xbox_account);
    }

    nethernet_signing_key_destroy(&listener->identity_key);
    nethernet_session_credentials_release(listener->credentials);
    nethernet_listener_gate_dispose(&listener->gate);

    if (listener->service_keys != NULL) {
        nethernet_jwk_set_clear(listener->service_keys);
        nethernet_release(allocator, listener->service_keys, sizeof(*listener->service_keys));
    }

    if (listener->identity_value != NULL) {
        nethernet_release(allocator, listener->identity_value, listener->identity_capacity);
    }

    if (listener->slots != NULL) {
        nethernet_release(allocator, listener->slots, listener->slot_count * sizeof(nethernet_listener_slot));
    }

    for (size_t index = 0; index < NETHERNET_TURN_SERVER_LIMIT; ++index) {
        nethernet_tls_profile_destroy(listener->relay_profiles[index]);
    }

    nethernet_secure_zero(listener->relay_servers, sizeof(listener->relay_servers));
    nethernet_release(allocator, listener, sizeof(*listener));
}

void nethernet_listener_release(nethernet_listener *listener)
{
    if (nethernet_atomic_u32_fetch_sub(&listener->references, 1) == 1) {
        listener_free(listener);
    }
}

static nethernet_status listener_copy_config(nethernet_listener *listener, const nethernet_listener_config *config)
{
    const nethernet_allocator *allocator = listener->allocator;
    listener->config = *config;
    nethernet_status copied = NETHERNET_STATUS_OK;

    listener->config.identity_domain =
        listener_copy_text(allocator, config->identity_domain, NETHERNET_TEXT_LIMIT, &copied);
    listener->config.service_discovery_url =
        listener_copy_text(allocator, config->service_discovery_url, NETHERNET_TEXT_LIMIT, &copied);
    listener->config.service_issuer = listener_copy_text(allocator, config->service_issuer, NETHERNET_TEXT_LIMIT,
                                                         &copied);
    listener->config.trust_anchors_pem =
        listener_copy_text(allocator, config->trust_anchors_pem, NETHERNET_PEM_TEXT_LIMIT, &copied);

    if (config->xbox_account != NULL) {
        nethernet_xbox_account_retain(config->xbox_account);
    }

    listener->config.tls_certificate_pem = NULL;
    listener->config.tls_private_key_pem = NULL;
    listener->config.service_keys_jwks = NULL;
    listener->config.identity_key = NULL;
    listener->config.public_addresses = listener->public_addresses;
    listener->config.stun_servers = NULL;
    listener->config.turn_servers = NULL;

    if (config->public_address_count > 0) {
        memcpy(listener->public_addresses, config->public_addresses,
               config->public_address_count * sizeof(nethernet_address));
    }

    nethernet_endpoint_announcement_copy(&listener->announcement, &config->announcement);

    if (copied != NETHERNET_STATUS_OK) {
        return copied;
    }

    if (listener->config.identity_domain == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    for (size_t index = 0; index < config->stun_server_count; ++index) {
        if (nethernet_ice_server_url_parse(config->stun_servers[index], &listener->stun_servers[index]) !=
                NETHERNET_STATUS_OK ||
            listener->stun_servers[index].transport != NETHERNET_ICE_TRANSPORT_UDP) {
            return NETHERNET_STATUS_INVALID_ARGUMENT;
        }
    }

    for (size_t index = 0; index < config->turn_server_count; ++index) {
        const nethernet_turn_server *server = &config->turn_servers[index];

        if (nethernet_relay_server_load(listener->allocator, server, &listener->relay_servers[index],
                                        &listener->relay_profiles[index]) != NETHERNET_STATUS_OK) {
            return NETHERNET_STATUS_INVALID_ARGUMENT;
        }
    }

    return NETHERNET_STATUS_OK;
}

static nethernet_status listener_prepare_security(nethernet_listener *listener, const nethernet_listener_config *config)
{
    const nethernet_allocator *allocator = listener->allocator;
    nethernet_status status = nethernet_listener_gate_init(&listener->gate, allocator, config->offer_rate_per_address,
                                                           config->offer_rate_total);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_session_credentials_create(allocator, &listener->credentials);
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_signing_key_import(&listener->identity_key, config->identity_key);
        status = status == NETHERNET_STATUS_OK ? status : NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    if (status == NETHERNET_STATUS_OK && config->tls_certificate_pem != NULL) {
        status = nethernet_tls_profile_create_server(allocator, config->tls_certificate_pem,
                                                     nethernet_bounded_length(config->tls_certificate_pem,
                                                                              NETHERNET_PEM_TEXT_LIMIT),
                                                     config->tls_private_key_pem,
                                                     nethernet_bounded_length(config->tls_private_key_pem,
                                                                              NETHERNET_PEM_TEXT_LIMIT),
                                                     &listener->tls);
    }

    if (status == NETHERNET_STATUS_OK && config->service_keys_jwks != NULL) {
        listener->service_keys = nethernet_allocate_zeroed(allocator, sizeof(nethernet_jwk_set),
                                                           _Alignof(nethernet_jwk_set));

        if (listener->service_keys == NULL) {
            return NETHERNET_STATUS_OUT_OF_MEMORY;
        }

        status = nethernet_jwk_set_load(listener->service_keys, config->service_keys_jwks,
                                        nethernet_bounded_length(config->service_keys_jwks, NETHERNET_PEM_TEXT_LIMIT));

        if (status != NETHERNET_STATUS_OK && status != NETHERNET_STATUS_OUT_OF_MEMORY) {
            status = NETHERNET_STATUS_INVALID_ARGUMENT;
        }
    }

    return status;
}

/* Whoever answers for the service over plain HTTP could name keys of its own. */
static bool listener_service_valid(const nethernet_listener_config *config)
{
    if (config->service_keys_jwks != NULL) {
        return config->service_issuer == NULL ||
               nethernet_bounded_length(config->service_issuer, NETHERNET_OPENID_URL_LIMIT + 1U) <=
                   NETHERNET_OPENID_URL_LIMIT;
    }

    if (!config->download_service_keys) {
        return true;
    }

    return (config->service_discovery_url != NULL || config->service_issuer != NULL) &&
           (config->service_discovery_url == NULL || nethernet_http_url_is_https(config->service_discovery_url)) &&
           (config->service_issuer == NULL || nethernet_http_url_is_https(config->service_issuer));
}

/* Worker number N binds the session port plus N. */
static bool listener_ports_valid(const nethernet_listener_config *config, const uint32_t slots)
{
    return config->session_address.port == 0 || config->session_address.port + (uint64_t)slots - 1 <= UINT16_MAX;
}

static bool listener_config_valid(const nethernet_listener_config *config)
{
    const bool xbox = !config->serve_xbox ||
                      (config->xbox_account != NULL && (config->xbox_signaling == NETHERNET_XBOX_SIGNALING_JSON_RPC ||
                                                        config->xbox_signaling == NETHERNET_XBOX_SIGNALING_WEBSOCKET));
    const bool publish = !config->publish_xbox_session || config->serve_xbox;

    return config->identity_key != NULL && config->max_sessions > 0 && xbox && publish &&
           listener_service_valid(config) &&
           config->offer_rate_per_address <= NETHERNET_LISTENER_OFFER_RATE_LIMIT &&
           config->offer_rate_total <= NETHERNET_LISTENER_OFFER_RATE_LIMIT &&
           (config->serve_endpoint || config->serve_lan || config->serve_xbox) &&
           (config->tls_certificate_pem == NULL) == (config->tls_private_key_pem == NULL) &&
           config->public_address_count <= NETHERNET_LISTENER_PUBLIC_LIMIT &&
           config->stun_server_count <= NETHERNET_LISTENER_STUN_LIMIT &&
           config->turn_server_count <= NETHERNET_TURN_SERVER_LIMIT &&
           (config->turn_servers != NULL || config->turn_server_count == 0) &&
           (!config->relay_only || config->turn_server_count > 0 || config->serve_xbox) &&
           (config->stun_servers != NULL || config->stun_server_count == 0) &&
           (config->public_addresses != NULL || config->public_address_count == 0);
}

nethernet_status nethernet_listener_create(nethernet_runtime *runtime, const nethernet_listener_config *config,
                                           const nethernet_listener_events *events, nethernet_listener **out_listener)
{
    if (out_listener == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    *out_listener = NULL;

    if (runtime == NULL || config == NULL || events == NULL || events->on_join == NULL ||
        !listener_config_valid(config) || !listener_ports_valid(config, nethernet_runtime_loop_count(runtime)) ||
        (config->xbox_account != NULL && config->xbox_account->runtime != runtime)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    const nethernet_allocator *allocator = nethernet_runtime_allocator(runtime);
    nethernet_listener *listener = nethernet_allocate_zeroed(allocator, sizeof(*listener),
                                                             _Alignof(nethernet_listener));

    if (listener == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    nethernet_atomic_u32_store(&listener->references, 1);
    listener->runtime = runtime;
    listener->allocator = allocator;
    listener->events = *events;
    listener->slot_count = nethernet_runtime_loop_count(runtime);
    listener->slots = nethernet_allocate_zeroed(allocator, listener->slot_count * sizeof(nethernet_listener_slot),
                                                _Alignof(nethernet_listener_slot));
    nethernet_status status = listener->slots == NULL ? NETHERNET_STATUS_OUT_OF_MEMORY
                                                      : listener_copy_config(listener, config);

    if (status == NETHERNET_STATUS_OK) {
        status = listener_prepare_security(listener, config);
    }

    while (status == NETHERNET_STATUS_OK && listener->network_id == 0) {
        listener->network_id = config->network_id;
        status = listener->network_id == 0 ? nethernet_random_u64(&listener->network_id) : status;
    }

    if (status != NETHERNET_STATUS_OK) {
        listener_free(listener);

        return status;
    }

    *out_listener = listener;
    nethernet_listener_begin_start(listener);

    return NETHERNET_STATUS_OK;
}

static void listener_close_task(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    nethernet_listener *listener = NETHERNET_CONTAINER_OF(task, nethernet_listener, close_task);

    if (listener->started) {
        nethernet_listener_begin_close(listener);
    }
}

void nethernet_listener_close(nethernet_listener *listener)
{
    if (listener == NULL || nethernet_atomic_u32_exchange(&listener->close_requested, 1) != 0) {
        return;
    }

    listener->close_task.run = listener_close_task;
    nethernet_worker_post(listener->slots[0].worker, &listener->close_task);
}

static void listener_announcement_run(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    listener_announcement_task *update = NETHERNET_CONTAINER_OF(task, listener_announcement_task, task);
    nethernet_listener *listener = update->listener;
    listener->announcement = update->announcement;
    nethernet_listener_lan_announce(listener);
    nethernet_listener_xbox_announce(listener);
    nethernet_release(listener->allocator, update, sizeof(*update));
    nethernet_listener_release(listener);
}

nethernet_status nethernet_listener_set_announcement(nethernet_listener *listener,
                                                     const nethernet_announcement *announcement)
{
    if (listener == NULL || announcement == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    listener_announcement_task *update =
        nethernet_allocate(listener->allocator, sizeof(*update), _Alignof(listener_announcement_task));

    if (update == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    *update = (listener_announcement_task){.task = {.run = listener_announcement_run}, .listener = listener};
    nethernet_endpoint_announcement_copy(&update->announcement, announcement);
    nethernet_atomic_u32_fetch_add(&listener->references, 1);
    nethernet_worker_post(listener->slots[0].worker, &update->task);

    return NETHERNET_STATUS_OK;
}

nethernet_address nethernet_listener_endpoint_address(const nethernet_listener *listener)
{
    nethernet_address address = listener->config.endpoint_address;
    address.port = (uint16_t)nethernet_atomic_u64_load(&listener->endpoint_local);

    return address;
}

nethernet_address nethernet_listener_lan_address(const nethernet_listener *listener)
{
    nethernet_address address = listener->config.lan_address;
    address.port = (uint16_t)nethernet_atomic_u64_load(&listener->lan_local);

    return address;
}

uint64_t nethernet_listener_network_id(const nethernet_listener *listener)
{
    return listener->network_id;
}

nethernet_status nethernet_identity_key_generate(uint8_t out_key[NETHERNET_IDENTITY_KEY_SIZE])
{
    nethernet_signing_key key;
    nethernet_status status = nethernet_crypto_library_acquire();

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_signing_key_generate(&key);
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_signing_key_export(&key, out_key);
        nethernet_signing_key_destroy(&key);
    }

    return status;
}

nethernet_status nethernet_identity_key_thumbprint(const uint8_t key[NETHERNET_IDENTITY_KEY_SIZE],
                                                   uint8_t out_thumbprint[NETHERNET_IDENTITY_THUMBPRINT_SIZE])
{
    nethernet_signing_key signing;
    nethernet_status status = nethernet_crypto_library_acquire();

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_signing_key_import(&signing, key);
    }

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    char canonical[256];
    size_t size = 0;
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, canonical, sizeof(canonical));
    nethernet_jwk_write_public(&writer, &signing);
    nethernet_signing_key_destroy(&signing);
    status = nethernet_json_writer_finish(&writer, &size);

    return status == NETHERNET_STATUS_OK ? nethernet_digest_sha256(canonical, size, out_thumbprint) : status;
}
