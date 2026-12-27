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
 * @file xbox_multiplayer_token.h
 * @brief Request of a multiplayer token: the authentication service signs a player key for one session.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_XBOX_SERVICE_XBOX_MULTIPLAYER_TOKEN_H
#define NETHERNET_SIGNALING_XBOX_SERVICE_XBOX_MULTIPLAYER_TOKEN_H

#include "nethernet/status.h"
#include "security/crypto/ec_public_point.h"
#include "signaling/xbox/account/xbox_account_record.h"

/** @brief Opaque request in progress. */
typedef struct nethernet_multiplayer_token_request nethernet_multiplayer_token_request;

/**
 * @brief Receives the token; the request is gone when it returns.
 *
 * @param context Value given to nethernet_multiplayer_token_request_start().
 * @param status  NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE when the account is not signed in, or the failure.
 * @param token   Signed token when @p status is NETHERNET_STATUS_OK, null otherwise.
 */
typedef void (*nethernet_multiplayer_token_handler)(void *context, nethernet_status status, const char *token);

/**
 * @brief Asks for a token whose "cpk" is @p key. Account worker only.
 *
 * @param account     Signed-in account.
 * @param key         Player key.
 * @param handler     Outcome consumer, called once unless cancelled, never inside this call.
 * @param context     Argument of @p handler.
 * @param out_request Receives the request.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_multiplayer_token_request_start(nethernet_xbox_account *account,
                                                           const nethernet_ec_public_point *key,
                                                           nethernet_multiplayer_token_handler handler, void *context,
                                                           nethernet_multiplayer_token_request **out_request);

/** @brief Abandons a request; its handler is not called. */
void nethernet_multiplayer_token_request_cancel(nethernet_multiplayer_token_request *request);

#endif /* NETHERNET_SIGNALING_XBOX_SERVICE_XBOX_MULTIPLAYER_TOKEN_H */
