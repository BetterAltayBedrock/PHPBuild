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
 * @file xbox_account.c
 * @brief Public Xbox account operations: creation, closing and references.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "nethernet/listener.h"
#include "core/base/container_of.h"
#include "core/encoding/bounded_text.h"
#include "core/memory/allocation.h"
#include "platform/runtime/runtime_access.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/random_uuid.h"
#include "security/crypto/secure_zero.h"
#include "security/crypto/text_copy.h"
#include "signaling/xbox/account/xbox_account_record.h"

/* Defaults of the account settings: the identity of the official Android client and the public services. */
#define ACCOUNT_DEFAULT_CLIENT_ID           "0000000048183522"
#define ACCOUNT_DEFAULT_DEVICE_TYPE         "Android"
#define ACCOUNT_DEFAULT_DEVICE_VERSION      "13"
#define ACCOUNT_DEFAULT_USER_AGENT          "XAL Android 2025.04.20250326.000"
#define ACCOUNT_DEFAULT_GAME_VERSION        NETHERNET_GAME_VERSION
#define ACCOUNT_DEFAULT_LIVE_DEVICE_CODE    "https://login.live.com/oauth20_connect.srf"
#define ACCOUNT_DEFAULT_LIVE_TOKEN          "https://login.live.com/oauth20_token.srf"
#define ACCOUNT_DEFAULT_DEVICE_AUTHENTICATE "https://device.auth.xboxlive.com/device/authenticate"
#define ACCOUNT_DEFAULT_SISU_AUTHORIZE      "https://sisu.xboxlive.com/authorize"
#define ACCOUNT_DEFAULT_XSTS_AUTHORIZE      "https://xsts.auth.xboxlive.com/xsts/authorize"
#define ACCOUNT_DEFAULT_PLAYFAB             "https://{title}.playfabapi.com"
#define ACCOUNT_DEFAULT_SESSION_DIRECTORY   "https://sessiondirectory.xboxlive.com"
#define ACCOUNT_DEFAULT_REAL_TIME_ACTIVITY  "wss://rta.xboxlive.com/connect"

void nethernet_xbox_account_config_init(nethernet_xbox_account_config *config)
{
    if (config == NULL) {
        return;
    }

    *config = (nethernet_xbox_account_config){
        .client_id = ACCOUNT_DEFAULT_CLIENT_ID,
        .device_type = ACCOUNT_DEFAULT_DEVICE_TYPE,
        .device_version = ACCOUNT_DEFAULT_DEVICE_VERSION,
        .user_agent = ACCOUNT_DEFAULT_USER_AGENT,
        .game_version = ACCOUNT_DEFAULT_GAME_VERSION,
        .request_timeout_ms = 30000,
    };
}

static bool account_copy(char *out, const size_t capacity, const char *text, const char *fallback)
{
    const char *value = text != NULL ? text : fallback;
    const size_t size = nethernet_bounded_length(value, NETHERNET_TEXT_LIMIT);

    if (size >= capacity) {
        return false;
    }

    memcpy(out, value, size + 1);

    return true;
}

static bool account_copy_addresses(nethernet_xbox_addresses *out, const nethernet_xbox_endpoints *endpoints)
{
    const nethernet_xbox_endpoints none = {0};
    const nethernet_xbox_endpoints *given = endpoints != NULL ? endpoints : &none;

    return account_copy(out->live_device_code, sizeof(out->live_device_code), given->live_device_code,
                        ACCOUNT_DEFAULT_LIVE_DEVICE_CODE) &&
           account_copy(out->live_token, sizeof(out->live_token), given->live_token, ACCOUNT_DEFAULT_LIVE_TOKEN) &&
           account_copy(out->device_authenticate, sizeof(out->device_authenticate), given->device_authenticate,
                        ACCOUNT_DEFAULT_DEVICE_AUTHENTICATE) &&
           account_copy(out->sisu_authorize, sizeof(out->sisu_authorize), given->sisu_authorize,
                        ACCOUNT_DEFAULT_SISU_AUTHORIZE) &&
           account_copy(out->xsts_authorize, sizeof(out->xsts_authorize), given->xsts_authorize,
                        ACCOUNT_DEFAULT_XSTS_AUTHORIZE) &&
           account_copy(out->playfab, sizeof(out->playfab), given->playfab, ACCOUNT_DEFAULT_PLAYFAB) &&
           account_copy(out->discovery, sizeof(out->discovery), given->discovery, NETHERNET_SERVICE_DISCOVERY_URL) &&
           account_copy(out->session_directory, sizeof(out->session_directory), given->session_directory,
                        ACCOUNT_DEFAULT_SESSION_DIRECTORY) &&
           account_copy(out->real_time_activity, sizeof(out->real_time_activity), given->real_time_activity,
                        ACCOUNT_DEFAULT_REAL_TIME_ACTIVITY);
}

/* Android devices identify themselves with a braced lowercase UUID. */
static nethernet_status account_identify(nethernet_xbox_account *account)
{
    char uuid[NETHERNET_UUID_TEXT_SIZE];
    nethernet_status status = nethernet_random_uuid(uuid, false);

    if (status == NETHERNET_STATUS_OK) {
        account->device_id[0] = '{';
        memcpy(account->device_id + 1, uuid, NETHERNET_UUID_TEXT_SIZE - 1);
        account->device_id[NETHERNET_UUID_TEXT_SIZE] = '}';
        account->device_id[NETHERNET_UUID_TEXT_SIZE + 1] = '\0';
        status = nethernet_random_uuid(account->session_device_id, false);
    }

    return status;
}

static void account_free(nethernet_xbox_account *account)
{
    const nethernet_allocator *allocator = account->allocator;
    nethernet_proof_key_destroy(&account->proof_key);
    nethernet_tls_profile_destroy(account->tls);

    nethernet_text_release(allocator, account->trust_anchors);

    nethernet_secure_zero(account, sizeof(*account));
    nethernet_release(allocator, account, sizeof(*account));
}

void nethernet_xbox_account_retain(nethernet_xbox_account *account)
{
    nethernet_atomic_u32_fetch_add(&account->references, 1);
}

void nethernet_xbox_account_release(nethernet_xbox_account *account)
{
    if (nethernet_atomic_u32_fetch_sub(&account->references, 1) == 1) {
        account_free(account);
    }
}

static void account_start(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    nethernet_xbox_account *account = NETHERNET_CONTAINER_OF(task, nethernet_xbox_account, start_task);

    if (nethernet_atomic_u32_load(&account->close_requested) == 0) {
        nethernet_xbox_account_begin(account);
    }

    nethernet_xbox_account_release(account);
}

static void account_finish_close(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    nethernet_xbox_account *account = NETHERNET_CONTAINER_OF(task, nethernet_xbox_account, finish_task);

    if (account->events.on_closed != NULL) {
        account->events.on_closed(account, account->events.user);
    }

    nethernet_xbox_account_release(account);
}

static void account_close(nethernet_worker_task *task, nethernet_worker *worker)
{
    nethernet_xbox_account *account = NETHERNET_CONTAINER_OF(task, nethernet_xbox_account, close_task);
    nethernet_xbox_account_stop(account);
    account->finish_task.run = account_finish_close;
    nethernet_worker_post(worker, &account->finish_task);
}

static nethernet_status account_prepare(nethernet_xbox_account *account, const nethernet_xbox_account_config *config)
{
    const bool copied =
        account_copy(account->client_id, sizeof(account->client_id), config->client_id, "") &&
        account_copy(account->device_type, sizeof(account->device_type), config->device_type, "") &&
        account_copy(account->device_version, sizeof(account->device_version), config->device_version, "") &&
        account_copy(account->user_agent, sizeof(account->user_agent), config->user_agent, "") &&
        account_copy(account->game_version, sizeof(account->game_version), config->game_version, "") &&
        account_copy(account->live.refresh_token, sizeof(account->live.refresh_token), config->refresh_token, "") &&
        account_copy_addresses(&account->addresses, config->endpoints);

    if (!copied) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_status status = nethernet_text_duplicate(account->allocator, config->trust_anchors_pem,
                                                       NETHERNET_PEM_TEXT_LIMIT, &account->trust_anchors);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_crypto_library_acquire();
    }

    if (status == NETHERNET_STATUS_OK) {
        const size_t anchors_size =
            account->trust_anchors != NULL ? nethernet_bounded_length(account->trust_anchors, NETHERNET_PEM_TEXT_LIMIT)
                                           : 0;
        status = nethernet_tls_profile_create_client(account->allocator, account->trust_anchors, anchors_size,
                                                     &account->tls);
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_proof_key_generate(&account->proof_key);
    }

    return status == NETHERNET_STATUS_OK ? account_identify(account) : status;
}

nethernet_status nethernet_xbox_account_create(nethernet_runtime *runtime, const nethernet_xbox_account_config *config,
                                               const nethernet_xbox_account_events *events,
                                               nethernet_xbox_account **out_account)
{
    if (out_account == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    *out_account = NULL;

    if (runtime == NULL || config == NULL || events == NULL || config->client_id == NULL ||
        config->device_type == NULL || config->device_version == NULL || config->user_agent == NULL ||
        config->game_version == NULL || config->request_timeout_ms == 0 ||
        ((config->refresh_token == NULL || config->refresh_token[0] == '\0') && events->on_device_code == NULL)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    const nethernet_allocator *allocator = nethernet_runtime_allocator(runtime);
    nethernet_xbox_account *account = nethernet_allocate_zeroed(allocator, sizeof(*account),
                                                                _Alignof(nethernet_xbox_account));

    if (account == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    account->runtime = runtime;
    account->allocator = allocator;
    account->worker = nethernet_runtime_worker_at(runtime, 0);
    account->events = *events;
    account->request_timeout_ms = config->request_timeout_ms;
    nethernet_atomic_u32_store(&account->references, 1);
    const nethernet_status status = account_prepare(account, config);

    if (status != NETHERNET_STATUS_OK) {
        account_free(account);

        return status;
    }

    *out_account = account;
    nethernet_xbox_account_retain(account);
    account->start_task.run = account_start;
    nethernet_worker_post(account->worker, &account->start_task);

    return NETHERNET_STATUS_OK;
}

void nethernet_xbox_account_close(nethernet_xbox_account *account)
{
    if (account == NULL || nethernet_atomic_u32_exchange(&account->close_requested, 1) != 0) {
        return;
    }

    account->close_task.run = account_close;
    nethernet_worker_post(account->worker, &account->close_task);
}

void nethernet_xbox_account_watch(nethernet_xbox_account *account, nethernet_xbox_account_watcher *watcher)
{
    watcher->next = account->watchers;
    account->watchers = watcher;
}

void nethernet_xbox_account_unwatch(nethernet_xbox_account *account, nethernet_xbox_account_watcher *watcher)
{
    for (nethernet_xbox_account_watcher **link = &account->watchers; *link != NULL; link = &(*link)->next) {
        if (*link == watcher) {
            *link = watcher->next;

            return;
        }
    }
}
