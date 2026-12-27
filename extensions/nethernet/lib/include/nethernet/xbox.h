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
 * @file xbox.h
 * @brief Xbox form: Microsoft account sign-in, Xbox Live and PlayFab tokens, and Minecraft service tokens.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_XBOX_H
#define NETHERNET_XBOX_H

#include <stdint.h>

#include "nethernet/linkage.h"
#include "nethernet/runtime.h"
#include "nethernet/status.h"

NETHERNET_EXTERN_C_BEGIN

/** @brief Who may find and join the published Xbox Live session. */
typedef enum nethernet_xbox_joinability {
    NETHERNET_XBOX_JOINABLE_BY_FRIENDS_OF_FRIENDS = 0, /**< Friends and their friends. */
    NETHERNET_XBOX_JOINABLE_BY_FRIENDS = 1,            /**< Friends of the account. */
    NETHERNET_XBOX_INVITE_ONLY = 2,                    /**< Invited players only. */
} nethernet_xbox_joinability;

/** @brief Protocol spoken with the Minecraft signaling service. */
typedef enum nethernet_xbox_signaling_protocol {
    /** JSON-RPC through the player messaging service, as the game does; players are addressed by messaging ID and
     *  sessions announce connection type 7. */
    NETHERNET_XBOX_SIGNALING_JSON_RPC = 0,
    /** Plain WebSocket messages; players are addressed by network ID and sessions announce connection type 3. */
    NETHERNET_XBOX_SIGNALING_WEBSOCKET = 1,
} nethernet_xbox_signaling_protocol;

/** @brief Opaque signed-in account. */
typedef struct nethernet_xbox_account nethernet_xbox_account;

/** @brief Identity of the signed-in user. */
typedef struct nethernet_xbox_profile {
    const char *xuid;      /**< Xbox user ID in decimal. */
    const char *gamertag;  /**< Gamertag. */
    const char *user_hash; /**< User hash that prefixes Xbox Live authorization headers. */
} nethernet_xbox_profile;

/**
 * @brief Base addresses of the services, replaceable to reach test doubles or proxies. A null member keeps the
 * default given in its description.
 */
typedef struct nethernet_xbox_endpoints {
    const char *live_device_code;    /**< "https://login.live.com/oauth20_connect.srf". */
    const char *live_token;          /**< "https://login.live.com/oauth20_token.srf". */
    const char *device_authenticate; /**< "https://device.auth.xboxlive.com/device/authenticate". */
    const char *sisu_authorize;      /**< "https://sisu.xboxlive.com/authorize". */
    const char *xsts_authorize;      /**< "https://xsts.auth.xboxlive.com/xsts/authorize". */
    const char *playfab;             /**< "https://{title}.playfabapi.com", "{title}" replaced by the title ID. */
    const char *discovery;           /**< Discovery document of the Minecraft services. */
    const char *session_directory;   /**< "https://sessiondirectory.xboxlive.com". */
    const char *real_time_activity;  /**< "wss://rta.xboxlive.com/connect". */
} nethernet_xbox_endpoints;

/** @brief Account callbacks; they run on the first worker of the runtime. */
typedef struct nethernet_xbox_account_events {
    /**
     * @brief The user must open @p verification_uri and enter @p user_code to sign in. May be null only with a refresh
     *        token.
     *
     * @param account          Account.
     * @param verification_uri Page to open.
     * @param user_code        Code to enter.
     * @param expires_in_s     Seconds the code stays valid.
     * @param user             Value of @c user.
     */
    void (*on_device_code)(nethernet_xbox_account *account, const char *verification_uri, const char *user_code,
                           uint32_t expires_in_s, void *user);

    /**
     * @brief A new refresh token was issued; store it to sign in again without a code. May be null.
     *
     * @param account       Account.
     * @param refresh_token Secret token.
     * @param user          Value of @c user.
     */
    void (*on_refresh_token)(nethernet_xbox_account *account, const char *refresh_token, void *user);

    /**
     * @brief The account is signed in to every service, or the first sign-in failed; called once. After a
     * failure the account stays idle until closed.
     *
     * @param account Account.
     * @param status  NETHERNET_STATUS_OK, NETHERNET_STATUS_AUTH_FAILED, NETHERNET_STATUS_TIMED_OUT or a network
     * failure.
     * @param profile Identity when @p status is NETHERNET_STATUS_OK, null otherwise.
     * @param user    Value of @c user.
     */
    void (*on_ready)(nethernet_xbox_account *account, nethernet_status status, const nethernet_xbox_profile *profile,
                     void *user);

    /**
     * @brief The service refused the refresh token of an account that was signed in: the user has to sign in again.
     *        May be null.
     *
     * With on_device_code a new code follows. Without it the account stays idle until closed; the published session and
     * the Xbox form of a listener work until their tokens expire, so create a new account with a new refresh token.
     *
     * @param account Account.
     * @param status  NETHERNET_STATUS_AUTH_FAILED.
     * @param user    Value of @c user.
     */
    void (*on_signed_out)(nethernet_xbox_account *account, nethernet_status status, void *user);

    /**
     * @brief Final callback; the handle dies when it returns.
     *
     * @param account Account.
     * @param user    Value of @c user.
     */
    void (*on_closed)(nethernet_xbox_account *account, void *user);

    /** @brief Value passed to the callbacks. */
    void *user;
} nethernet_xbox_account_events;

/** @brief Account settings; strings are copied. */
typedef struct nethernet_xbox_account_config {
    const char *refresh_token;                 /**< Refresh token from an earlier sign-in, or null for a device code. */
    const char *client_id;                     /**< Microsoft application ID. */
    const char *device_type;                   /**< Xbox Live device type, such as "Android". */
    const char *device_version;                /**< Device version text. */
    const char *user_agent;                    /**< User agent of the Xbox Live requests. */
    const char *game_version;                  /**< Game version announced to the Minecraft services. */
    const char *trust_anchors_pem;             /**< Authorities trusted for HTTPS; null uses the system store. */
    const nethernet_xbox_endpoints *endpoints; /**< Service addresses, or null for the defaults. */
    uint32_t request_timeout_ms;               /**< Deadline of each request. */
} nethernet_xbox_account_config;

/**
 * @brief Fills @p config with defaults: the Android client of the game, version NETHERNET_GAME_VERSION,
 * system trust store, default endpoints and 30-second requests.
 *
 * @param config Settings to initialize; null is ignored.
 */
NETHERNET_API void nethernet_xbox_account_config_init(nethernet_xbox_account_config *config);

/**
 * @brief Starts signing in; on_ready reports the outcome and tokens are renewed in the background. Any thread.
 *
 * @param runtime     Runtime; it must outlive the account.
 * @param config      Settings; copied.
 * @param events      Callbacks; copied.
 * @param out_account Receives the handle.
 * @return NETHERNET_STATUS_OK when started, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_xbox_account_create(
    nethernet_runtime *runtime, const nethernet_xbox_account_config *config,
    const nethernet_xbox_account_events *events, nethernet_xbox_account **out_account);

/**
 * @brief Stops the account; listeners and dials that use it must be closed first. on_closed follows. Any thread.
 *
 * @param account Account.
 */
NETHERNET_API void nethernet_xbox_account_close(nethernet_xbox_account *account);

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_XBOX_H */
