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
 * @file service_key_cache.h
 * @brief Keys of the authentication service, downloaded through discovery and OpenID Connect and kept current.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_AUTHORIZATION_SERVICE_KEY_CACHE_H
#define NETHERNET_SIGNALING_AUTHORIZATION_SERVICE_KEY_CACHE_H

#include <stdbool.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "platform/runtime/name_resolver/name_resolver.h"
#include "platform/runtime/worker.h"
#include "security/jose/jwk_set.h"
#include "security/tls/tls_profile.h"

#define NETHERNET_SERVICE_KEY_RETRY_MIN_MS       5000u    /**< First delay after a failed download. */
#define NETHERNET_SERVICE_KEY_RETRY_MAX_MS       300000u  /**< Longest delay between failed downloads. */
#define NETHERNET_SERVICE_KEY_DEMAND_MIN_MS      60000u   /**< Shortest interval between downloads asked for on
                                                               demand. */
#define NETHERNET_SERVICE_KEY_DOCUMENT_LIMIT     1048576u /**< Largest document accepted. */
#define NETHERNET_SERVICE_KEY_REQUEST_TIMEOUT_MS 15000u   /**< Deadline of each download. */

/** @brief Opaque cache. */
typedef struct nethernet_service_key_cache nethernet_service_key_cache;

/** @brief Cache settings. */
typedef struct nethernet_service_key_cache_config {
    nethernet_name_resolver *resolver; /**< Resolver of the service host names. */
    const nethernet_tls_profile *tls;  /**< Client profile for the downloads; must outlive the cache. */
    const char *discovery_url;         /**< Discovery document, over https; used when @c issuer is null. */
    const char *issuer;                /**< Issuer of the service, an https URL, or null to read it from discovery. */
    uint32_t refresh_ms;               /**< Interval between renewals after a successful download. */
} nethernet_service_key_cache_config;

/**
 * @brief Called on the cache worker after every download attempt, successful or not.
 *
 * @param context Value given to nethernet_service_key_cache_create().
 */
typedef void (*nethernet_service_key_cache_notify)(void *context);

/**
 * @brief Creates a cache and starts the first download. Worker thread only.
 *
 * @param worker    Worker that owns the cache.
 * @param allocator Provider; must outlive the cache.
 * @param config    Settings; strings are copied.
 * @param notify    Called after each attempt.
 * @param context   Argument of @p notify.
 * @param out_cache Receives the cache.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_service_key_cache_create(nethernet_worker *worker, const nethernet_allocator *allocator,
                                                    const nethernet_service_key_cache_config *config,
                                                    nethernet_service_key_cache_notify notify, void *context,
                                                    nethernet_service_key_cache **out_cache);

/** @brief Cancels any download and frees the cache; null is ignored. Worker thread only. */
void nethernet_service_key_cache_destroy(nethernet_service_key_cache *cache);

/** @brief Returns the current keys, or null before the first successful download. */
const nethernet_jwk_set *nethernet_service_key_cache_keys(const nethernet_service_key_cache *cache);

/** @brief Returns the issuer, configured or discovered, or null while unknown. */
const char *nethernet_service_key_cache_issuer(const nethernet_service_key_cache *cache);

/** @brief Returns true while a download is in progress. */
bool nethernet_service_key_cache_busy(const nethernet_service_key_cache *cache);

/**
 * @brief Asks for a download now, for a token that names an unknown key.
 *
 * Anybody can send such tokens, so the downloads started here are limited, also while the service fails: with keys,
 * one within NETHERNET_SERVICE_KEY_DEMAND_MIN_MS of the last successful or requested one; without keys, one within
 * NETHERNET_SERVICE_KEY_RETRY_MIN_MS of the last requested one.
 *
 * @param cache Cache.
 * @return True when a download is running after the call.
 */
bool nethernet_service_key_cache_request_refresh(nethernet_service_key_cache *cache);

#endif /* NETHERNET_SIGNALING_AUTHORIZATION_SERVICE_KEY_CACHE_H */
