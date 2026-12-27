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
 * @file xbox_account_record.h
 * @brief Record of an Xbox account shared by the sign-in chain, signaling and session publishing.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_XBOX_ACCOUNT_XBOX_ACCOUNT_RECORD_H
#define NETHERNET_SIGNALING_XBOX_ACCOUNT_XBOX_ACCOUNT_RECORD_H

#include <stdbool.h>
#include <stdint.h>

#include "nethernet/xbox.h"
#include "core/concurrency/atomic.h"
#include "platform/runtime/worker.h"
#include "security/crypto/proof_key.h"
#include "security/tls/tls_profile.h"
#include "signaling/xbox/account/xbox_clock.h"
#include "signaling/xbox/account/xbox_service_documents.h"
#include "signaling/xbox/account/xbox_sign_in_documents.h"
#include "signaling/xbox/account/xbox_signature.h"
#include "web/http/http_fetch.h"

#define NETHERNET_XBOX_URL_LIMIT      512u     /**< Longest service address kept. */
#define NETHERNET_XBOX_RETRY_MIN_MS   5000u    /**< First delay after a failed request. */
#define NETHERNET_XBOX_RETRY_MAX_MS   300000u  /**< Longest delay between failed requests. */
#define NETHERNET_XBOX_RENEW_MARGIN_S 600      /**< Renewal ahead of the earliest expiry. */
#define NETHERNET_XBOX_RESPONSE_LIMIT 1048576u /**< Largest answer accepted. */
#define NETHERNET_XBOX_SCRATCH_SIZE   ((3u * NETHERNET_XBOX_SECRET_LIMIT) + 4096u) /**< Request body buffer. */

/** @brief Step of the sign-in chain. */
typedef enum nethernet_xbox_stage {
    NETHERNET_XBOX_STAGE_IDLE = 0,     /**< Signed in, waiting for the next renewal. */
    NETHERNET_XBOX_STAGE_DEVICE_CODE,  /**< Asking for a device code. */
    NETHERNET_XBOX_STAGE_POLL,         /**< Waiting for the user to enter the code. */
    NETHERNET_XBOX_STAGE_REFRESH,      /**< Refreshing the Microsoft account token. */
    NETHERNET_XBOX_STAGE_DEVICE_TOKEN, /**< Authenticating the device. */
    NETHERNET_XBOX_STAGE_SISU,         /**< SISU authorization. */
    NETHERNET_XBOX_STAGE_PLAYFAB_XSTS, /**< XSTS token for PlayFab. */
    NETHERNET_XBOX_STAGE_DISCOVERY,    /**< Discovery of the Minecraft services. */
    NETHERNET_XBOX_STAGE_PLAYFAB,      /**< PlayFab sign-in. */
    NETHERNET_XBOX_STAGE_MINECRAFT,    /**< Minecraft service token. */
    NETHERNET_XBOX_STAGE_CLOSED,       /**< Closed. */
} nethernet_xbox_stage;

/** @brief Internal observer told when tokens change; runs on the account worker. */
typedef struct nethernet_xbox_account_watcher {
    struct nethernet_xbox_account_watcher *next; /**< Next observer. */
    void (*on_tokens)(void *context);            /**< Tokens were issued or renewed. */
    void *context;                               /**< Argument of @c on_tokens. */
} nethernet_xbox_account_watcher;

/** @brief Service addresses after defaults were applied. */
typedef struct nethernet_xbox_addresses {
    char live_device_code[NETHERNET_XBOX_URL_LIMIT];    /**< Device code endpoint. */
    char live_token[NETHERNET_XBOX_URL_LIMIT];          /**< Token endpoint. */
    char device_authenticate[NETHERNET_XBOX_URL_LIMIT]; /**< Device token endpoint. */
    char sisu_authorize[NETHERNET_XBOX_URL_LIMIT];      /**< SISU endpoint. */
    char xsts_authorize[NETHERNET_XBOX_URL_LIMIT];      /**< XSTS endpoint. */
    char playfab[NETHERNET_XBOX_URL_LIMIT];             /**< PlayFab base with "{title}". */
    char discovery[NETHERNET_XBOX_URL_LIMIT];           /**< Discovery document. */
    char session_directory[NETHERNET_XBOX_URL_LIMIT];   /**< MPSD base. */
    char real_time_activity[NETHERNET_XBOX_URL_LIMIT];  /**< RTA WebSocket. */
} nethernet_xbox_addresses;

/** @brief Account. */
struct nethernet_xbox_account {
    nethernet_atomic_u32 references;                           /**< Owner reference plus users and tasks. */
    nethernet_atomic_u32 close_requested;                      /**< nethernet_xbox_account_close() was called. */
    nethernet_runtime *runtime;                                /**< Runtime. */
    const nethernet_allocator *allocator;                      /**< Provider. */
    nethernet_worker *worker;                                  /**< First worker; every step runs there. */
    nethernet_xbox_account_events events;                      /**< Callbacks. */
    nethernet_xbox_addresses addresses;                        /**< Service addresses. */
    char client_id[64];                                        /**< Microsoft application ID. */
    char device_type[32];                                      /**< Device type. */
    char device_version[32];                                   /**< Device version. */
    char user_agent[128];                                      /**< User agent. */
    char game_version[32];                                     /**< Game version. */
    char device_id[48];                                        /**< Device identifier for Xbox Live. */
    char session_device_id[48];                                /**< Device identifier for the Minecraft services. */
    uint32_t request_timeout_ms;                               /**< Deadline of each request. */
    char *trust_anchors;                                       /**< Copy of the PEM anchors, or null. */
    nethernet_tls_profile *tls;                                /**< HTTPS profile. */
    nethernet_proof_key proof_key;                             /**< Device key. */
    nethernet_xbox_clock clock;                                /**< Time of the services. */
    nethernet_xbox_stage stage;                                /**< Current step. */
    nethernet_http_fetch *fetch;                               /**< Request in flight, or null. */
    nethernet_timer timer;                                     /**< Retry, poll and renewal. */
    uint32_t retry_ms;                                         /**< Next retry delay. */
    bool ready;                                                /**< Signed in at least once. */
    bool reported;                                             /**< on_ready was called. */
    nethernet_live_device_code device_code;                    /**< Current device code. */
    int64_t device_code_expires;                               /**< Unix time the device code expires. */
    nethernet_live_token live;                                 /**< Microsoft account tokens. */
    nethernet_live_token incoming;                             /**< Answer being read. */
    int64_t live_expires;                                      /**< Unix time the access token expires. */
    nethernet_xbox_token device_token;                         /**< Device token. */
    nethernet_sisu_tokens sisu;                                /**< User, title and XSTS tokens. */
    nethernet_xbox_token playfab_xsts;                         /**< XSTS token for PlayFab. */
    char auth_service[NETHERNET_XBOX_URL_LIMIT];               /**< Minecraft authorization service. */
    char auth_issuer[NETHERNET_XBOX_URL_LIMIT];                /**< Issuer of multiplayer tokens. */
    char signaling_service[NETHERNET_XBOX_URL_LIMIT];          /**< Minecraft signaling service. */
    char playfab_title_id[32];                                 /**< PlayFab title ID. */
    nethernet_playfab_login playfab;                           /**< PlayFab session. */
    nethernet_minecraft_token minecraft;                       /**< Minecraft service token. */
    char xbox_authorization[NETHERNET_XBOX_SECRET_LIMIT + 96]; /**< "XBL3.0 x=<uhs>;<token>" for xboxlive.com. */
    nethernet_xbox_account_watcher *watchers;                  /**< Observers of token changes. */
    char scratch[NETHERNET_XBOX_SCRATCH_SIZE];                 /**< Body of the request being built. */
    nethernet_worker_task start_task;                          /**< Starts the chain. */
    nethernet_worker_task close_task;                          /**< Stops the chain. */
    nethernet_worker_task finish_task;                         /**< Reports on_closed. */
};

/** @brief Drops a reference; the last one frees the account. Any thread. */
void nethernet_xbox_account_release(nethernet_xbox_account *account);

/** @brief Takes a reference. Any thread. */
void nethernet_xbox_account_retain(nethernet_xbox_account *account);

/** @brief Starts the chain on the account worker. */
void nethernet_xbox_account_begin(nethernet_xbox_account *account);

/** @brief Stops the chain on the account worker. */
void nethernet_xbox_account_stop(nethernet_xbox_account *account);

/**
 * @brief Computes the Signature header of a request to an Xbox Live service with the device key and the time of the
 * services.
 *
 * @param account       Account.
 * @param method        Request method.
 * @param url           Absolute URL of the request.
 * @param authorization Value of the Authorization header, or null.
 * @param body          Request body; may be null when @p body_size is zero.
 * @param body_size     Body size.
 * @param out           Receives the base64 text, terminated.
 * @return The statuses of nethernet_xbox_signature_compute().
 */
nethernet_status nethernet_xbox_account_sign(const nethernet_xbox_account *account, const char *method, const char *url,
                                             const char *authorization, const void *body, size_t body_size,
                                             char out[NETHERNET_XBOX_SIGNATURE_TEXT_SIZE]);

/** @brief Returns true once the account holds valid service tokens; account worker only. */
bool nethernet_xbox_account_is_ready(const nethernet_xbox_account *account);

/** @brief Registers an observer; account worker only. */
void nethernet_xbox_account_watch(nethernet_xbox_account *account, nethernet_xbox_account_watcher *watcher);

/** @brief Removes an observer; account worker only. */
void nethernet_xbox_account_unwatch(nethernet_xbox_account *account, nethernet_xbox_account_watcher *watcher);

#endif /* NETHERNET_SIGNALING_XBOX_ACCOUNT_XBOX_ACCOUNT_RECORD_H */
