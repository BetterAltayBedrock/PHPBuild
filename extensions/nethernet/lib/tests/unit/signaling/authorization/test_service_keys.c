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
 * @file test_service_keys.c
 * @brief Tests of the service key download and of joins that wait for it.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "nethernet/dial.h"
#include "nethernet/listener.h"
#include "core/concurrency/atomic.h"
#include "core/encoding/base64.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/runtime_access.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/public_key_info.h"
#include "security/identity/identity_assertion.h"
#include "security/jose/jwk.h"
#include "security/jose/jws.h"
#include "signaling/authorization/discovery_document.h"
#include "signaling/authorization/openid_configuration.h"
#include "signaling/authorization/service_key_cache.h"
#include "web/http/http_server.h"
#include "test_certificates.h"
#include "unity.h"
#include "worker_check.h"

/* Stand-in for the Minecraft services: discovery, OpenID configuration and key set over HTTPS. */
typedef struct service_stand_in {
    nethernet_runtime *runtime;
    nethernet_http_server *server;
    nethernet_tls_profile *tls;
    nethernet_signing_key key;
    uint16_t port;
    int discovery_requests;
    int configuration_requests;
    int key_requests;
    bool hold_keys;
    bool fail_keys;
    nethernet_http_exchange *held;
    char keys_json[1024];
} service_stand_in;

static service_stand_in service;

static void service_keys_json(void)
{
    char point[512];
    size_t size = 0;
    nethernet_ec_public_point public_point;
    nethernet_signing_key_public_point(&service.key, &public_point);
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, point, sizeof(point));
    nethernet_jwk_write_point(&writer, &public_point);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_json_writer_finish(&writer, &size));
    snprintf(service.keys_json, sizeof(service.keys_json), "{\"keys\":[{\"kid\":\"svc\",\"use\":\"sig\",%s]}",
             point + 1);
}

static void service_respond_keys(nethernet_http_exchange *exchange)
{
    nethernet_http_exchange_respond(exchange, 200, "application/json", service.keys_json, strlen(service.keys_json));
}

static void service_handle(void *context, nethernet_http_exchange *exchange, const nethernet_http_message *request)
{
    (void)context;
    char body[512];

    if (nethernet_text_view_equals(request->target, "/discovery")) {
        ++service.discovery_requests;
        snprintf(body, sizeof(body),
                 "{\"result\":{\"serviceEnvironments\":{\"auth\":{\"prod\":{\"issuer\":\"https://localhost:%u/\","
                 "\"serviceUri\":\"https://localhost:%u\"}}},\"supportedEnvironments\":{}}}",
                 service.port, service.port);
        nethernet_http_exchange_respond(exchange, 200, "application/json", body, strlen(body));
    } else if (nethernet_text_view_equals(request->target, "/.well-known/openid-configuration")) {
        ++service.configuration_requests;
        snprintf(body, sizeof(body),
                 "{\"issuer\":\"https://localhost:%u/\",\"jwks_uri\":\"https://localhost:%u/keys\","
                 "\"id_token_signing_alg_values_supported\":[\"ES384\"]}",
                 service.port, service.port);
        nethernet_http_exchange_respond(exchange, 200, "application/json", body, strlen(body));
    } else if (nethernet_text_view_equals(request->target, "/keys")) {
        ++service.key_requests;

        if (service.fail_keys) {
            nethernet_http_exchange_respond(exchange, 500, NULL, NULL, 0);
        } else if (service.hold_keys) {
            service.held = exchange;
        } else {
            service_respond_keys(exchange);
        }
    } else {
        nethernet_http_exchange_respond(exchange, 404, NULL, NULL, 0);
    }
}

static void service_poll(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(service.runtime, 1));
}

static void service_start(void)
{
    memset(&service, 0, sizeof(service));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &service.runtime));
    const nethernet_allocator *allocator = nethernet_runtime_allocator(service.runtime);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_signing_key_generate(&service.key));
    service_keys_json();
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tls_profile_create_server(allocator, test_server_certificate_pem,
                                                              strlen(test_server_certificate_pem), test_server_key_pem,
                                                              strlen(test_server_key_pem), &service.tls));
    const nethernet_http_server_config server = {
        .bind_address = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}},
        .tls = service.tls,
        .request_limit = 65536,
        .request_timeout_ms = 10000,
        .connection_limit = 32,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_http_server_open(nethernet_runtime_worker_at(service.runtime, 0), allocator,
                                                     &server, service_handle, NULL, &service.server));
    service.port = nethernet_http_server_local_address(service.server).port;
}

static void service_stop(void)
{
    if (service.held != NULL) {
        nethernet_http_exchange_respond(service.held, 503, NULL, NULL, 0);
    }

    nethernet_http_server_close(service.server);

    for (int round = 0; round < 20; ++round) {
        service_poll();
    }

    nethernet_tls_profile_destroy(service.tls);
    nethernet_signing_key_destroy(&service.key);
    nethernet_runtime_destroy(service.runtime);
}

void setUp(void)
{
    test_worker_check_reset();
    service_start();
}

void tearDown(void)
{
    service_stop();
    TEST_ASSERT_EQUAL_UINT32(0, test_worker_check_failures());
}

static void test_documents_are_read(void)
{
    static const char discovery[] =
        "{\"result\":{\"serviceEnvironments\":{\"auth\":{\"prod\":{\"issuer\":\"https://auth.example/\","
        "\"playFabTitleId\":\"20CA2\"},\"dev\":{}}}}}";
    char value[64];
    const nethernet_allocator *allocator = nethernet_runtime_allocator(service.runtime);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_discovery_document_setting(allocator, discovery, strlen(discovery), "auth",
                                                               "issuer", value, sizeof(value)));
    TEST_ASSERT_EQUAL_STRING("https://auth.example/", value);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_discovery_document_setting(allocator, discovery, strlen(discovery), "auth",
                                                               "playFabTitleId", value, sizeof(value)));
    TEST_ASSERT_EQUAL_STRING("20CA2", value);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_discovery_document_setting(allocator, discovery, strlen(discovery), "signaling",
                                                               "serviceUri", value, sizeof(value)));
    TEST_ASSERT_EQUAL_INT(
        NETHERNET_STATUS_BUFFER_TOO_SMALL,
        nethernet_discovery_document_setting(allocator, discovery, strlen(discovery), "auth", "issuer", value, 8));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_discovery_document_setting(allocator, "{", 1, "auth", "issuer", value,
                                                               sizeof(value)));

    nethernet_openid_configuration configuration;
    static const char openid[] = "{\"issuer\":\"https://a/\",\"jwks_uri\":\"https://a/keys\"}";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_openid_configuration_read(openid, strlen(openid), &configuration));
    TEST_ASSERT_EQUAL_STRING("https://a/keys", configuration.jwks_uri);
    static const char plain[] = "{\"issuer\":\"https://a/\",\"jwks_uri\":\"http://a/keys\"}";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_openid_configuration_read(plain, strlen(plain), &configuration));
}

typedef struct cache_watch {
    int notifications;
} cache_watch;

static void on_cache(void *context)
{
    cache_watch *watch = context;
    ++watch->notifications;
}

static nethernet_runtime *client_runtime;

static void poll_both(int *counter, const int target)
{
    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 10000;

    while (*counter < target && nethernet_monotonic_clock_now_ms() < deadline) {
        service_poll();
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(client_runtime, 1));
    }

    TEST_ASSERT_TRUE(*counter >= target);
}

static void test_cache_downloads_through_discovery_and_refuses_bad_answers(void)
{
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &client_runtime));
    nethernet_worker *worker = nethernet_runtime_worker_at(client_runtime, 0);
    const nethernet_allocator *allocator = nethernet_runtime_allocator(client_runtime);
    nethernet_tls_profile *tls = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tls_profile_create_client(allocator, test_authority_pem,
                                                                                   strlen(test_authority_pem), &tls));
    char discovery_url[128];
    snprintf(discovery_url, sizeof(discovery_url), "https://localhost:%u/discovery", service.port);
    nethernet_service_key_cache_config cache_config = {
        .resolver = nethernet_runtime_name_resolver(client_runtime),
        .tls = tls,
        .discovery_url = discovery_url,
        .issuer = NULL,
        .refresh_ms = 3600000,
    };
    cache_watch watch = {0};
    nethernet_service_key_cache *cache = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_service_key_cache_create(worker, allocator, &cache_config, on_cache, &watch,
                                                             &cache));
    TEST_ASSERT_NULL(nethernet_service_key_cache_keys(cache));
    TEST_ASSERT_NULL(nethernet_service_key_cache_issuer(cache));
    poll_both(&watch.notifications, 1);

    const nethernet_jwk_set *keys = nethernet_service_key_cache_keys(cache);
    TEST_ASSERT_NOT_NULL(keys);
    TEST_ASSERT_EQUAL_size_t(1, keys->count);
    TEST_ASSERT_EQUAL_STRING("svc", keys->entries[0].key_id);
    char issuer[64];
    snprintf(issuer, sizeof(issuer), "https://localhost:%u/", service.port);
    TEST_ASSERT_EQUAL_STRING(issuer, nethernet_service_key_cache_issuer(cache));
    TEST_ASSERT_EQUAL_INT(1, service.discovery_requests);
    TEST_ASSERT_EQUAL_INT(1, service.configuration_requests);
    TEST_ASSERT_EQUAL_INT(1, service.key_requests);

    TEST_ASSERT_FALSE(nethernet_service_key_cache_request_refresh(cache));
    TEST_ASSERT_FALSE(nethernet_service_key_cache_busy(cache));
    nethernet_service_key_cache_destroy(cache);

    /* A configured issuer skips discovery; a failed download keeps no keys and reports the attempt. */
    service.fail_keys = true;
    cache_config.discovery_url = NULL;
    cache_config.issuer = issuer;
    watch.notifications = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_service_key_cache_create(worker, allocator, &cache_config, on_cache, &watch,
                                                             &cache));
    poll_both(&watch.notifications, 1);
    TEST_ASSERT_NULL(nethernet_service_key_cache_keys(cache));
    TEST_ASSERT_EQUAL_INT(1, service.discovery_requests);
    TEST_ASSERT_EQUAL_INT(2, service.key_requests);
    TEST_ASSERT_FALSE(nethernet_service_key_cache_busy(cache));

    service.fail_keys = false;
    TEST_ASSERT_TRUE(nethernet_service_key_cache_request_refresh(cache));
    TEST_ASSERT_TRUE(nethernet_service_key_cache_busy(cache));
    poll_both(&watch.notifications, 2);
    TEST_ASSERT_NOT_NULL(nethernet_service_key_cache_keys(cache));

    TEST_ASSERT_TRUE(nethernet_service_key_cache_request_refresh(cache) == false);
    nethernet_service_key_cache_destroy(cache);

    /* Tokens with unknown keys may ask at any rate: while the service fails they cause one more download, not one
     * after another. The configuration names another issuer than this one, so every attempt fails. */
    char failing[64];
    snprintf(failing, sizeof(failing), "https://127.0.0.1:%u/", service.port);
    cache_config.issuer = failing;
    service.configuration_requests = 0;
    watch.notifications = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_service_key_cache_create(worker, allocator, &cache_config, on_cache, &watch,
                                                             &cache));
    poll_both(&watch.notifications, 1);
    TEST_ASSERT_TRUE(nethernet_service_key_cache_request_refresh(cache));
    poll_both(&watch.notifications, 2);
    TEST_ASSERT_EQUAL_INT(2, service.configuration_requests);

    for (int offer = 0; offer < 100; ++offer) {
        TEST_ASSERT_FALSE(nethernet_service_key_cache_request_refresh(cache));
    }

    nethernet_service_key_cache_destroy(cache);

    /* Nobody on the path may answer for the service. */
    cache_config.issuer = "http://localhost/";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_service_key_cache_create(worker, allocator, &cache_config, on_cache, &watch,
                                                             &cache));
    cache_config.issuer = NULL;
    cache_config.discovery_url = "http://localhost/discovery";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_service_key_cache_create(worker, allocator, &cache_config, on_cache, &watch,
                                                             &cache));
    nethernet_tls_profile_destroy(tls);

    for (int round = 0; round < 10; ++round) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(client_runtime, 1));
    }

    nethernet_runtime_destroy(client_runtime);
}

/* Listener whose first key download is held, so the first join waits for it. */
typedef struct join_watch {
    nethernet_atomic_u32 ready;
    nethernet_atomic_u32 joins;
    nethernet_atomic_u32 verified;
    nethernet_atomic_u32 opened;
    nethernet_atomic_u32 closed;
    nethernet_atomic_pointer session;
    char claims[512];
} join_watch;

static join_watch watch_state;

static void listener_ready(nethernet_listener *listener, const nethernet_status status, void *user)
{
    (void)listener;
    (void)user;
    TEST_WORKER_CHECK((NETHERNET_STATUS_OK) == (status));
    nethernet_atomic_u32_store(&watch_state.ready, 1);
}

static void session_open(nethernet_session *session, void *user)
{
    (void)user;
    nethernet_session_retain(session);
    nethernet_atomic_pointer_store(&watch_state.session, session);
    nethernet_atomic_u32_store(&watch_state.opened, 1);
}

static void session_closed(nethernet_session *session, const nethernet_close_reason reason, void *user)
{
    (void)session;
    (void)reason;
    (void)user;
}

static bool listener_join(nethernet_listener *listener, const nethernet_join_request *request,
                          nethernet_session_events *out, void *user)
{
    (void)listener;
    (void)user;
    nethernet_atomic_u32_fetch_add(&watch_state.joins, 1);

    if (request->player_verified && request->player_claims_size < sizeof(watch_state.claims)) {
        memcpy(watch_state.claims, request->player_claims, request->player_claims_size);
        nethernet_atomic_u32_store(&watch_state.verified, 1);
    }

    *out = (nethernet_session_events){
        .on_open = NULL,
        .on_message = NULL,
        .on_writable = NULL,
        .on_closed = session_closed,
        .user = NULL,
    };

    return request->player_verified;
}

static void listener_closed(nethernet_listener *listener, void *user)
{
    (void)listener;
    (void)user;
    nethernet_atomic_u32_store(&watch_state.closed, 1);
}

static bool wait_serving(const nethernet_atomic_u32 *flag)
{
    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 15000;

    while (nethernet_atomic_u32_load(flag) == 0 && nethernet_monotonic_clock_now_ms() < deadline) {
        service_poll();
    }

    return nethernet_atomic_u32_load(flag) != 0;
}

static size_t player_token(const nethernet_signing_key *player, char *out, const size_t capacity)
{
    nethernet_ec_public_point point;
    uint8_t der[NETHERNET_PUBLIC_KEY_INFO_LIMIT];
    char der_text[256];
    nethernet_signing_key_public_point(player, &point);
    const size_t der_size = nethernet_public_key_info_write(&point, der, sizeof(der));
    der_text[nethernet_base64_encode(der, der_size, NETHERNET_BASE64_STANDARD, der_text, sizeof(der_text))] = '\0';
    const long long expires = time(NULL) + 3600;
    char claims[1024];
    snprintf(claims, sizeof(claims),
             "{\"aud\":\"" NETHERNET_IDENTITY_MULTIPLAYER_AUDIENCE "\",\"cpk\":\"%s\",\"exp\":%lld,"
             "\"iss\":\"https://localhost:%u/\",\"xid\":\"2535400000000001\",\"xname\":\"Steve\"}",
             der_text, expires, service.port);
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_jws_sign(nethernet_runtime_allocator(service.runtime), &service.key,
                                             "{\"alg\":\"ES384\",\"kid\":\"svc\",\"typ\":\"JWT\"}", claims,
                                             strlen(claims), false,
                                             (nethernet_text_output){.buffer = out, .capacity = capacity,
                                                                     .size = &size}));

    return size;
}

static void test_join_waits_for_the_first_key_download(void)
{
    memset(&watch_state, 0, sizeof(watch_state));
    service.hold_keys = true;
    nethernet_runtime *runtime = NULL;
    nethernet_runtime_config runtime_config;
    nethernet_runtime_config_init(&runtime_config);
    runtime_config.worker_count = 2;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&runtime_config, &runtime));

    uint8_t identity_key[NETHERNET_IDENTITY_KEY_SIZE];
    uint8_t player_scalar[NETHERNET_IDENTITY_KEY_SIZE];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_identity_key_generate(identity_key));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_identity_key_generate(player_scalar));
    char discovery_url[128];
    snprintf(discovery_url, sizeof(discovery_url), "https://localhost:%u/discovery", service.port);

    nethernet_listener_config config;
    nethernet_listener_config_init(&config);
    config.session_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    config.endpoint_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    config.identity_key = identity_key;
    config.service_discovery_url = discovery_url;
    config.trust_anchors_pem = test_authority_pem;
    config.require_player_identity = true;
    /* A single offer: the join that waited must not count again when it is handled. */
    config.offer_rate_per_address = 1;
    config.offer_rate_total = 1;
    nethernet_listener *listener = NULL;
    nethernet_listener_events events = {
        .on_ready = listener_ready,
        .on_join = listener_join,
        .on_closed = listener_closed,
        .user = NULL,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_listener_create(runtime, &config, &events, &listener));
    TEST_ASSERT_TRUE(wait_serving(&watch_state.ready));

    for (uint64_t deadline = nethernet_monotonic_clock_now_ms() + 10000;
         service.held == NULL && nethernet_monotonic_clock_now_ms() < deadline;) {
        service_poll();
    }

    TEST_ASSERT_NOT_NULL(service.held);

    nethernet_signing_key player;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_signing_key_import(&player, player_scalar));
    static char token[4096];
    player_token(&player, token, sizeof(token));
    nethernet_signing_key_destroy(&player);

    nethernet_endpoint_dial_config dial;
    nethernet_endpoint_dial_config_init(&dial);
    dial.server_address = nethernet_listener_endpoint_address(listener);
    dial.host = "localhost";
    dial.local_address = (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0,
                                             .ip = {127, 0, 0, 1}};
    dial.player_token = token;
    dial.player_key = player_scalar;
    dial.events = (nethernet_session_events){
        .on_open = session_open,
        .on_message = NULL,
        .on_writable = NULL,
        .on_closed = session_closed,
        .user = NULL,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_endpoint_dial(runtime, &dial));

    for (uint64_t settle = nethernet_monotonic_clock_now_ms() + 300; nethernet_monotonic_clock_now_ms() < settle;) {
        service_poll();
    }

    TEST_ASSERT_EQUAL_UINT32(0, nethernet_atomic_u32_load(&watch_state.joins));
    service.hold_keys = false;
    service_respond_keys(service.held);
    service.held = NULL;
    TEST_ASSERT_TRUE(wait_serving(&watch_state.verified));
    TEST_ASSERT_NOT_NULL(strstr(watch_state.claims, "\"xname\":\"Steve\""));
    TEST_ASSERT_TRUE(wait_serving(&watch_state.opened));

    nethernet_session_release(nethernet_atomic_pointer_load(&watch_state.session));
    nethernet_listener_close(listener);
    TEST_ASSERT_TRUE(wait_serving(&watch_state.closed));

    for (uint64_t settle = nethernet_monotonic_clock_now_ms() + 100; nethernet_monotonic_clock_now_ms() < settle;) {
        service_poll();
    }

    nethernet_runtime_destroy(runtime);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_documents_are_read);
    RUN_TEST(test_cache_downloads_through_discovery_and_refuses_bad_answers);
    RUN_TEST(test_join_waits_for_the_first_key_download);

    return UNITY_END();
}
