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
 * @file service_key_cache.c
 * @brief Keys of the authentication service, downloaded through discovery and OpenID Connect and kept current.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/authorization/service_key_cache.h"

#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "core/timing/timer_wheel.h"
#include "signaling/authorization/discovery_document.h"
#include "signaling/authorization/openid_configuration.h"
#include "web/http/http_fetch.h"
#include "web/http/http_names.h"
#include "web/http/http_url.h"

#define SERVICE_KEY_OPENID_PATH "/.well-known/openid-configuration"

typedef enum service_key_stage {
    SERVICE_KEY_IDLE = 0,
    SERVICE_KEY_DISCOVERY,
    SERVICE_KEY_OPENID,
    SERVICE_KEY_KEYS,
} service_key_stage;

struct nethernet_service_key_cache {
    const nethernet_allocator *allocator;
    nethernet_worker *worker;
    nethernet_service_key_cache_config config;
    nethernet_service_key_cache_notify notify;
    void *context;
    service_key_stage stage;
    nethernet_http_fetch *fetch;
    nethernet_timer timer;
    uint32_t retry_ms;
    uint64_t last_success_ms;
    uint64_t last_demand_ms;
    bool demanded; /* A token caused a download before: last_demand_ms holds a time. */
    bool has_keys;
    bool issuer_known;
    nethernet_jwk_set keys;
    nethernet_jwk_set staging;
    char discovery_url[NETHERNET_OPENID_URL_LIMIT + 1];
    char issuer[NETHERNET_OPENID_URL_LIMIT + 1];
    char jwks_uri[NETHERNET_OPENID_URL_LIMIT + 1];
    char openid_url[NETHERNET_OPENID_URL_LIMIT + sizeof(SERVICE_KEY_OPENID_PATH)];
};

static void cache_begin(nethernet_service_key_cache *cache);

static void cache_schedule(nethernet_service_key_cache *cache, const uint32_t delay_ms)
{
    nethernet_timer_wheel *timers = nethernet_worker_timers(cache->worker);
    nethernet_timer_wheel_cancel(timers, &cache->timer);
    nethernet_timer_wheel_arm(timers, &cache->timer, nethernet_monotonic_clock_now_ms() + delay_ms);
}

static void cache_finish(nethernet_service_key_cache *cache, const bool success)
{
    cache->stage = SERVICE_KEY_IDLE;
    cache->fetch = NULL;

    if (success) {
        cache->retry_ms = NETHERNET_SERVICE_KEY_RETRY_MIN_MS;
        cache->last_success_ms = nethernet_monotonic_clock_now_ms();
        cache_schedule(cache, cache->config.refresh_ms);
    } else {
        cache_schedule(cache, cache->retry_ms);
        cache->retry_ms = cache->retry_ms >= NETHERNET_SERVICE_KEY_RETRY_MAX_MS / 2 ? NETHERNET_SERVICE_KEY_RETRY_MAX_MS
                                                                                    : cache->retry_ms * 2;
    }

    cache->notify(cache->context);
}

static void cache_on_document(void *context, nethernet_status status, const nethernet_http_message *response);

static bool cache_fetch(nethernet_service_key_cache *cache, const service_key_stage stage, const char *url)
{
    const nethernet_http_fetch_setup setup = {
        .url = url,
        .method = NULL,
        .content_type = NULL,
        .body = NULL,
        .body_size = 0,
        .headers = NETHERNET_HTTP_ACCEPT_JSON,
        .tls = cache->config.tls,
        .response_limit = NETHERNET_SERVICE_KEY_DOCUMENT_LIMIT,
        .timeout_ms = NETHERNET_SERVICE_KEY_REQUEST_TIMEOUT_MS,
    };
    cache->stage = stage;

    return nethernet_http_fetch_start(cache->config.resolver, cache->worker, cache->allocator, &setup,
                                      cache_on_document, cache, &cache->fetch) == NETHERNET_STATUS_OK;
}

/* The configuration lives at the issuer followed by the well-known path, without a doubled slash. */
static bool cache_set_issuer(nethernet_service_key_cache *cache, const char *issuer)
{
    const size_t size = nethernet_bounded_length(issuer, NETHERNET_TEXT_LIMIT);

    if (size == 0 || size > NETHERNET_OPENID_URL_LIMIT || !nethernet_http_url_is_https(issuer)) {
        return false;
    }

    memcpy(cache->issuer, issuer, size + 1);
    const size_t base = issuer[size - 1] == '/' ? size - 1 : size;
    memcpy(cache->openid_url, issuer, base);
    memcpy(cache->openid_url + base, SERVICE_KEY_OPENID_PATH, sizeof(SERVICE_KEY_OPENID_PATH));
    cache->issuer_known = true;

    return true;
}

static bool cache_same_issuer(const char *left, const char *right)
{
    size_t left_size = nethernet_bounded_length(left, NETHERNET_OPENID_URL_LIMIT);
    size_t right_size = nethernet_bounded_length(right, NETHERNET_OPENID_URL_LIMIT);
    left_size -= left_size > 0 && left[left_size - 1] == '/' ? 1 : 0;
    right_size -= right_size > 0 && right[right_size - 1] == '/' ? 1 : 0;

    return left_size == right_size && memcmp(left, right, left_size) == 0;
}

static bool cache_advance(nethernet_service_key_cache *cache, const nethernet_http_message *response)
{
    const char *body = (const char *)response->body;

    if (cache->stage == SERVICE_KEY_DISCOVERY) {
        char issuer[NETHERNET_OPENID_URL_LIMIT + 1];

        return nethernet_discovery_document_setting(cache->allocator, body, response->body_size,
                                                    NETHERNET_DISCOVERY_SERVICE_AUTH,
                                                    NETHERNET_DISCOVERY_SETTING_ISSUER, issuer, sizeof(issuer)) ==
               NETHERNET_STATUS_OK && cache_set_issuer(cache, issuer) &&
               cache_fetch(cache, SERVICE_KEY_OPENID, cache->openid_url);
    }

    if (cache->stage == SERVICE_KEY_OPENID) {
        nethernet_openid_configuration configuration;

        if (nethernet_openid_configuration_read(body, response->body_size, &configuration) != NETHERNET_STATUS_OK ||
            !cache_same_issuer(configuration.issuer, cache->issuer)) {
            return false;
        }

        memcpy(cache->jwks_uri, configuration.jwks_uri, sizeof(cache->jwks_uri));

        return cache_fetch(cache, SERVICE_KEY_KEYS, cache->jwks_uri);
    }

    if (nethernet_jwk_set_load(&cache->staging, body, response->body_size) != NETHERNET_STATUS_OK) {
        nethernet_jwk_set_clear(&cache->staging);

        return false;
    }

    nethernet_jwk_set_clear(&cache->keys);
    cache->keys = cache->staging;
    memset(&cache->staging, 0, sizeof(cache->staging));
    cache->has_keys = true;
    cache_finish(cache, true);

    return true;
}

static void cache_on_document(void *context, const nethernet_status status, const nethernet_http_message *response)
{
    nethernet_service_key_cache *cache = context;
    cache->fetch = NULL;
    const bool advanced = status == NETHERNET_STATUS_OK && response->status == NETHERNET_HTTP_OK &&
                          cache_advance(cache, response);

    if (!advanced) {
        cache_finish(cache, false);
    }
}

static void cache_begin(nethernet_service_key_cache *cache)
{
    bool started;

    if (cache->issuer_known) {
        started = cache_fetch(cache, SERVICE_KEY_OPENID, cache->openid_url);
    } else {
        started = cache_fetch(cache, SERVICE_KEY_DISCOVERY, cache->discovery_url);
    }

    if (!started) {
        cache_finish(cache, false);
    }
}

static void cache_timer_fired(nethernet_timer *timer, void *context)
{
    (void)timer;
    nethernet_service_key_cache *cache = context;

    if (cache->stage == SERVICE_KEY_IDLE) {
        cache_begin(cache);
    }
}

nethernet_status nethernet_service_key_cache_create(nethernet_worker *worker, const nethernet_allocator *allocator,
                                                    const nethernet_service_key_cache_config *config,
                                                    const nethernet_service_key_cache_notify notify, void *context,
                                                    nethernet_service_key_cache **out_cache)
{
    *out_cache = NULL;

    if (config == NULL || notify == NULL || config->resolver == NULL || config->tls == NULL ||
        config->refresh_ms == 0 || (config->issuer == NULL && config->discovery_url == NULL) ||
        (config->discovery_url != NULL &&
         (nethernet_bounded_length(config->discovery_url, NETHERNET_TEXT_LIMIT) > NETHERNET_OPENID_URL_LIMIT ||
          !nethernet_http_url_is_https(config->discovery_url)))) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_service_key_cache *cache =
        nethernet_allocate_zeroed(allocator, sizeof(*cache), _Alignof(nethernet_service_key_cache));

    if (cache == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    cache->allocator = allocator;
    cache->worker = worker;
    cache->config = *config;
    cache->notify = notify;
    cache->context = context;
    cache->retry_ms = NETHERNET_SERVICE_KEY_RETRY_MIN_MS;
    nethernet_timer_init(&cache->timer, cache_timer_fired, cache);

    const bool located =
        config->discovery_url == NULL || NETHERNET_ARRAY_TEXT_COPY(cache->discovery_url, config->discovery_url);

    if (!located || (config->issuer != NULL && !cache_set_issuer(cache, config->issuer))) {
        nethernet_release(allocator, cache, sizeof(*cache));

        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    cache->config.discovery_url = NULL;
    cache->config.issuer = NULL;
    cache_schedule(cache, 0);
    *out_cache = cache;

    return NETHERNET_STATUS_OK;
}

void nethernet_service_key_cache_destroy(nethernet_service_key_cache *cache)
{
    if (cache == NULL) {
        return;
    }

    nethernet_timer_wheel_cancel(nethernet_worker_timers(cache->worker), &cache->timer);

    if (cache->fetch != NULL) {
        nethernet_http_fetch_cancel(cache->fetch);
    }

    nethernet_jwk_set_clear(&cache->keys);
    nethernet_jwk_set_clear(&cache->staging);
    nethernet_release(cache->allocator, cache, sizeof(*cache));
}

const nethernet_jwk_set *nethernet_service_key_cache_keys(const nethernet_service_key_cache *cache)
{
    return cache->has_keys ? &cache->keys : NULL;
}

const char *nethernet_service_key_cache_issuer(const nethernet_service_key_cache *cache)
{
    return cache->issuer_known ? cache->issuer : NULL;
}

bool nethernet_service_key_cache_busy(const nethernet_service_key_cache *cache)
{
    return cache->stage != SERVICE_KEY_IDLE;
}

bool nethernet_service_key_cache_request_refresh(nethernet_service_key_cache *cache)
{
    if (cache->stage != SERVICE_KEY_IDLE) {
        return true;
    }

    const uint64_t now_ms = nethernet_monotonic_clock_now_ms();
    const uint64_t interval_ms =
        cache->has_keys ? NETHERNET_SERVICE_KEY_DEMAND_MIN_MS : NETHERNET_SERVICE_KEY_RETRY_MIN_MS;

    if ((cache->has_keys && now_ms - cache->last_success_ms < interval_ms) ||
        (cache->demanded && now_ms - cache->last_demand_ms < interval_ms)) {
        return false;
    }

    cache->demanded = true;
    cache->last_demand_ms = now_ms;
    cache_begin(cache);

    return cache->stage != SERVICE_KEY_IDLE;
}
