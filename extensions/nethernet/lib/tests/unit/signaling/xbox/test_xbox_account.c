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
 * @file test_xbox_account.c
 * @brief Tests of the request signature and of the account sign-in chain against local service doubles.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "nethernet/xbox.h"
#include "core/encoding/base64.h"
#include "core/memory/default_allocator.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/runtime_access.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/verification_key.h"
#include "signaling/xbox/account/xbox_account_record.h"
#include "signaling/xbox/account/xbox_clock.h"
#include "signaling/xbox/account/xbox_service_documents.h"
#include "signaling/xbox/account/xbox_sign_in_documents.h"
#include "signaling/xbox/account/xbox_signature.h"
#include "web/http/http_server.h"
#include "unity.h"

static void test_signature_verifies_with_the_proof_key(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    nethernet_proof_key key;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_proof_key_generate(&key));
    char text[NETHERNET_XBOX_SIGNATURE_TEXT_SIZE];
    static const char body[] = "{\"a\":1}";
    const int64_t now_ns = 1700000000LL * 1000000000LL;
    const nethernet_xbox_signed_request signed_request = {
        .unix_time_ns = now_ns,
        .method = "POST",
        .target = nethernet_xbox_signature_target("https://device.auth.xboxlive.com/authorize"),
        .authorization = NULL,
        .body = body,
        .body_size = strlen(body),
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_xbox_signature_compute(nethernet_default_allocator(), &key, &signed_request, text));
    TEST_ASSERT_EQUAL_STRING("/", nethernet_xbox_signature_target("wss://rta.xboxlive.com"));
    TEST_ASSERT_EQUAL_STRING("/connect?a=1", nethernet_xbox_signature_target("wss://rta.xboxlive.com/connect?a=1"));
    TEST_ASSERT_EQUAL_STRING("/path", nethernet_xbox_signature_target("/path"));
    uint8_t decoded[80];
    size_t size = 0;
    TEST_ASSERT_TRUE(nethernet_base64_decode(text, strlen(text), NETHERNET_BASE64_STANDARD, decoded, sizeof(decoded),
                                             &size));
    TEST_ASSERT_EQUAL_size_t(76, size);
    TEST_ASSERT_EQUAL_HEX8(0, decoded[0]);
    TEST_ASSERT_EQUAL_HEX8(1, decoded[3]);
    uint64_t filetime = 0;

    for (size_t index = 0; index < 8; ++index) {
        filetime = filetime << 8 | decoded[4 + index];
    }

    TEST_ASSERT_EQUAL_UINT64(17000000000000000ULL + 116444736000000000ULL, filetime);

    uint8_t message[128];
    memcpy(message, decoded, 4);
    size_t length = 4;
    message[length++] = 0;
    memcpy(message + length, decoded + 4, 8);
    length += 8;
    message[length++] = 0;
    memcpy(message + length, "POST", 4);
    length += 4;
    message[length++] = 0;
    memcpy(message + length, "/authorize", 10);
    length += 10;
    message[length++] = 0;
    message[length++] = 0;
    memcpy(message + length, body, strlen(body));
    length += strlen(body);
    message[length++] = 0;
    nethernet_verification_key verifier;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_verification_key_import_ec(&verifier, NETHERNET_SIGNATURE_ES256, key.point.x,
                                                               key.point.y, 32));
    TEST_ASSERT_TRUE(nethernet_verification_key_verify(&verifier, message, length, decoded + 12, 64));
    message[length - 2] ^= 1;
    TEST_ASSERT_FALSE(nethernet_verification_key_verify(&verifier, message, length, decoded + 12, 64));
    nethernet_verification_key_destroy(&verifier);
    nethernet_proof_key_destroy(&key);
}

static void test_clock_follows_the_date_of_the_services(void)
{
    nethernet_xbox_clock clock = {0};
    nethernet_http_message response = {0};
    TEST_ASSERT_FALSE(nethernet_xbox_clock_observe(&clock, &response, 1000));
    TEST_ASSERT_EQUAL_INT64(0, nethernet_xbox_clock_skew_s(&clock));

    static const char name[] = "date";
    static const char ahead[] = "Sun, 06 Nov 1994 08:49:37 GMT";
    response.header_count = 1;
    response.headers[0].name = (nethernet_text_view){.data = name, .size = 4};
    response.headers[0].value = (nethernet_text_view){.data = ahead, .size = sizeof(ahead) - 1};
    TEST_ASSERT_TRUE(nethernet_xbox_clock_observe(&clock, &response, 784111777 - 3600));
    TEST_ASSERT_EQUAL_INT64(3600, nethernet_xbox_clock_skew_s(&clock));
    TEST_ASSERT_FALSE(nethernet_xbox_clock_observe(&clock, &response, 784111777 - 3598));
    TEST_ASSERT_EQUAL_INT64(3598, nethernet_xbox_clock_skew_s(&clock));
    TEST_ASSERT_TRUE(nethernet_xbox_clock_observe(&clock, &response, 784111777 + 7200));
    TEST_ASSERT_EQUAL_INT64(-7200, nethernet_xbox_clock_skew_s(&clock));
    TEST_ASSERT_TRUE(nethernet_xbox_clock_observe(&clock, &response, 784111777 + 4));
    TEST_ASSERT_EQUAL_INT64(0, nethernet_xbox_clock_skew_s(&clock));

    static const char garbage[] = "yesterday";
    response.headers[0].value = (nethernet_text_view){.data = garbage, .size = sizeof(garbage) - 1};
    TEST_ASSERT_TRUE(nethernet_xbox_clock_observe(&clock, &response, 784111777 - 3600) == false);
    TEST_ASSERT_EQUAL_INT64(0, nethernet_xbox_clock_skew_s(&clock));

    const int64_t system_s = nethernet_xbox_clock_system_s();
    nethernet_atomic_u64_store(&clock.skew_s, (uint64_t)-90);
    TEST_ASSERT_INT64_WITHIN(2, system_s - 90, nethernet_xbox_clock_now_s(&clock));
    TEST_ASSERT_INT64_WITHIN(2, system_s - 90, nethernet_xbox_clock_now_ns(&clock) / 1000000000LL);
}

/* Doubles of the Microsoft, Xbox Live, PlayFab and Minecraft services. */
typedef struct services {
    int64_t clock_ahead_s;
    bool date_on_live;
    int refused_signatures;
    int accepted_signatures;
    uint16_t port;
    int polls;
    int refreshes;
    int signed_requests;
    int device_tokens;
    bool playfab_token_seen;
    bool minecraft_ticket_seen;
    bool refresh_refused;
    const char *refresh_error; /* Error code that answers every refresh, or null. */
    int code_requests;
} services;

static services doubles;

static bool body_contains(const nethernet_http_message *request, const char *text)
{
    char copy[8192];
    const size_t size = request->body_size < sizeof(copy) - 1 ? request->body_size : sizeof(copy) - 1;
    memcpy(copy, request->body, size);
    copy[size] = '\0';

    return strstr(copy, text) != NULL;
}

static bool header_present(const nethernet_http_message *request, const char *name)
{
    return nethernet_http_message_header(request, name).data != NULL;
}

/* Writes the Date header of a service whose clock runs ahead of this machine. */
static void service_date(char *out, const size_t capacity)
{
    static const char *const days[] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"};
    static const char *const months[] = {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
    };
    const int64_t now = time(NULL) + doubles.clock_ahead_s;
    const int64_t day_number = now / 86400;
    const int64_t second_of_day = now % 86400;

    /* Civil date from the day number, after Howard Hinnant's algorithm. */
    const int64_t shifted = day_number + 719468;
    const int64_t era = shifted / 146097;
    const int64_t day_of_era = shifted - (era * 146097);
    const int64_t year_of_era = (day_of_era - (day_of_era / 1460) + (day_of_era / 36524) - (day_of_era / 146096)) / 365;
    const int64_t day_of_year = day_of_era - ((365 * year_of_era) + (year_of_era / 4) - (year_of_era / 100));
    const int64_t month_index = ((5 * day_of_year) + 2) / 153;
    const int64_t day = day_of_year - (((153 * month_index) + 2) / 5) + 1;
    const int64_t month = month_index < 10 ? month_index + 3 : month_index - 9;
    const int64_t year = year_of_era + (era * 400) + (month <= 2 ? 1 : 0);
    (void)snprintf(out, capacity, "Date: %s, %02d %s %04d %02d:%02d:%02d GMT\r\n", days[day_number % 7], (int)day,
                   months[month - 1], (int)year, (int)(second_of_day / 3600), (int)((second_of_day / 60) % 60),
                   (int)(second_of_day % 60));
}

static void respond_dated(nethernet_http_exchange *exchange, const uint16_t status, const char *body, const bool dated)
{
    char date[64];
    service_date(date, sizeof(date));
    nethernet_http_exchange_respond_with(exchange, status, "application/json", dated ? date : NULL, body, strlen(body));
}

static void respond_json(nethernet_http_exchange *exchange, const uint16_t status, const char *body)
{
    respond_dated(exchange, status, body, doubles.date_on_live);
}

/* Reads the time a request was signed at, in Unix seconds. */
static int64_t signature_time(const nethernet_http_message *request)
{
    const nethernet_text_view text = nethernet_http_message_header(request, "Signature");
    uint8_t decoded[80];
    size_t size = 0;
    uint64_t filetime = 0;
    TEST_ASSERT_TRUE(nethernet_base64_decode(text.data, text.size, NETHERNET_BASE64_STANDARD, decoded, sizeof(decoded),
                                             &size));
    TEST_ASSERT_EQUAL_size_t(76, size);

    for (size_t index = 0; index < 8; ++index) {
        filetime = filetime << 8 | decoded[4 + index];
    }

    return (int64_t)((filetime - 116444736000000000ULL) / 10000000ULL);
}

static void handle_live(nethernet_http_exchange *exchange, const nethernet_http_message *request)
{
    if (nethernet_text_view_equals(request->target, "/live/connect")) {
        doubles.code_requests++;
        respond_json(exchange, 200,
                     "{\"device_code\":\"DC\",\"user_code\":\"ABCD-1234\",\"verification_uri\":"
                     "\"https://www.microsoft.com/link\",\"interval\":1,\"expires_in\":900}");
    } else if (body_contains(request, "grant_type=urn%3Aietf%3Aparams%3Aoauth%3Agrant-type%3Adevice_code")) {
        doubles.polls++;
        respond_json(exchange, doubles.polls == 1 ? 400 : 200,
                     doubles.polls == 1 ? "{\"error\":\"authorization_pending\"}"
                                        : "{\"access_token\":\"AT\",\"refresh_token\":\"RT1\",\"expires_in\":3600}");
    } else if (body_contains(request, "grant_type=refresh_token")) {
        doubles.refreshes++;

        if (doubles.refresh_error != NULL) {
            char error[64];
            snprintf(error, sizeof(error), "{\"error\":\"%s\"}", doubles.refresh_error);
            respond_json(exchange, 400, error);

            return;
        }

        const bool refused = doubles.refresh_refused && body_contains(request, "refresh_token=BAD");
        respond_json(exchange, refused ? 400 : 200,
                     refused ? "{\"error\":\"invalid_grant\"}"
                             : "{\"access_token\":\"AT2\",\"refresh_token\":\"RT2\",\"expires_in\":3600}");
    } else {
        respond_json(exchange, 400, "{\"error\":\"unsupported_grant_type\"}");
    }
}

static void handle_xbox(nethernet_http_exchange *exchange, const nethernet_http_message *request)
{
    static const char claims[] =
        "\"NotAfter\":\"2099-01-01T00:00:00.0000000Z\",\"DisplayClaims\":{\"xui\":[{\"uhs\":\"UHS\",\"xid\":"
        "\"2535400000000001\",\"gtg\":\"Steve\"}]}";
    char body[1024];

    if (header_present(request, "Signature") && header_present(request, "x-xbl-contract-version")) {
        doubles.signed_requests++;
        const int64_t difference = signature_time(request) - (time(NULL) + doubles.clock_ahead_s);

        /* Xbox Live refuses signatures made too far from its own time. */
        if (difference > 15 || difference < -15) {
            doubles.refused_signatures++;
            respond_dated(exchange, 401, "{}", true);

            return;
        }

        doubles.accepted_signatures++;
    }

    if (nethernet_text_view_equals(request->target, "/device")) {
        doubles.device_tokens++;
        TEST_ASSERT_TRUE(body_contains(request, "\"AuthMethod\":\"ProofOfPossession\""));
        respond_dated(exchange, 200, "{\"Token\":\"DT\",\"NotAfter\":\"2099-01-01T00:00:00Z\"}", true);
    } else if (nethernet_text_view_equals(request->target, "/sisu")) {
        TEST_ASSERT_TRUE(body_contains(request, "\"DeviceToken\":\"DT\""));
        TEST_ASSERT_TRUE(body_contains(request, "\"AccessToken\":\"t=AT"));
        snprintf(body, sizeof(body),
                 "{\"UserToken\":{\"Token\":\"UT\",%s},\"TitleToken\":{\"Token\":\"TT\",%s},"
                 "\"AuthorizationToken\":{\"Token\":\"XT\",%s}}",
                 claims, claims, claims);
        respond_dated(exchange, 200, body, true);
    } else if (nethernet_text_view_equals(request->target, "/xsts")) {
        TEST_ASSERT_TRUE(body_contains(request, "\"RelyingParty\":\"http://playfab.xboxlive.com/\""));
        TEST_ASSERT_TRUE(body_contains(request, "\"UserTokens\":[\"UT\"]"));
        snprintf(body, sizeof(body), "{\"Token\":\"PX\",%s}", claims);
        respond_dated(exchange, 200, body, true);
    }
}

static void handle(void *context, nethernet_http_exchange *exchange, const nethernet_http_message *request)
{
    (void)context;
    char body[1024];

    if (request->target.size > 5 && memcmp(request->target.data, "/live", 5) == 0) {
        handle_live(exchange, request);
    } else if (nethernet_text_view_equals(request->target, "/device") ||
    nethernet_text_view_equals(request->target, "/sisu") || nethernet_text_view_equals(request->target, "/xsts")) {
        handle_xbox(exchange, request);
    } else if (nethernet_text_view_equals(request->target, "/discovery")) {
        snprintf(
            body, sizeof(body),
            "{\"result\":{\"serviceEnvironments\":{\"auth\":{\"prod\":{\"serviceUri\":\"http://127.0.0.1:%u/auth\","
            "\"issuer\":\"http://127.0.0.1:%u/\",\"playFabTitleId\":\"20CA2\"}},\"signaling\":{\"prod\":"
            "{\"serviceUri\":\"ws://127.0.0.1:%u\"}}}}}",
            doubles.port, doubles.port, doubles.port);
        respond_json(exchange, 200, body);
    } else if (nethernet_text_view_equals(request->target, "/pf/20ca2/Client/LoginWithXbox")) {
        doubles.playfab_token_seen = body_contains(request, "\"XboxToken\":\"XBL3.0 x=UHS;PX\"") &&
                                     body_contains(request, "\"TitleId\":\"20CA2\"");
        respond_json(exchange, 200,
                     "{\"code\":200,\"status\":\"OK\",\"data\":{\"SessionTicket\":\"ST\","
                     "\"PlayFabId\":\"PF1\",\"EntityToken\":{}}}");
    } else if (nethernet_text_view_equals(request->target, "/auth/api/v1.0/session/start")) {
        doubles.minecraft_ticket_seen =
            body_contains(request, "\"token\":\"ST\"") && body_contains(request, "\"tokenType\":\"PlayFab\"");
        respond_json(exchange, 200,
                     "{\"result\":{\"authorizationHeader\":\"MCToken abc\",\"validUntil\":"
                     "\"2099-01-01T00:00:00Z\",\"treatments\":[]}}");
    } else {
        nethernet_http_exchange_respond(exchange, 404, NULL, NULL, 0);
    }
}

typedef struct account_watch {
    int codes;
    int ready;
    int closed;
    int signed_out;
    nethernet_status status;
    char user_code[32];
    char refresh_token[64];
    char xuid[32];
    char gamertag[32];
} account_watch;

static void on_device_code(nethernet_xbox_account *account, const char *verification_uri, const char *user_code,
                           const uint32_t expires_in_s, void *user)
{
    (void)account;
    account_watch *watch = user;
    TEST_ASSERT_EQUAL_STRING("https://www.microsoft.com/link", verification_uri);
    TEST_ASSERT_EQUAL_UINT32(900, expires_in_s);
    snprintf(watch->user_code, sizeof(watch->user_code), "%s", user_code);
    watch->codes++;
}

static void on_refresh_token(nethernet_xbox_account *account, const char *refresh_token, void *user)
{
    (void)account;
    account_watch *watch = user;
    snprintf(watch->refresh_token, sizeof(watch->refresh_token), "%s", refresh_token);
}

static void on_ready(nethernet_xbox_account *account, const nethernet_status status,
                     const nethernet_xbox_profile *profile, void *user)
{
    (void)account;
    account_watch *watch = user;
    watch->ready++;
    watch->status = status;

    if (profile != NULL) {
        snprintf(watch->xuid, sizeof(watch->xuid), "%s", profile->xuid);
        snprintf(watch->gamertag, sizeof(watch->gamertag), "%s", profile->gamertag);
    }
}

static void on_signed_out(nethernet_xbox_account *account, const nethernet_status status, void *user)
{
    (void)account;
    account_watch *watch = user;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_AUTH_FAILED, status);
    watch->signed_out++;
}

static void on_closed(nethernet_xbox_account *account, void *user)
{
    (void)account;
    account_watch *watch = user;
    watch->closed++;
}

static nethernet_runtime *runtime;
static nethernet_http_server *server;
static nethernet_xbox_endpoints endpoints;
static char addresses[8][128];

void setUp(void)
{
    memset(&doubles, 0, sizeof(doubles));
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    const nethernet_http_server_config server_config = {
        .bind_address = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}},
        .tls = NULL,
        .request_limit = 65536,
        .request_timeout_ms = 10000,
        .connection_limit = 32,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_http_server_open(nethernet_runtime_worker_at(runtime, 0),
                                                     nethernet_runtime_allocator(runtime), &server_config, handle, NULL,
                                                     &server));
    doubles.port = nethernet_http_server_local_address(server).port;
    static const char *const paths[] = {
        "/live/connect", "/live/token", "/device", "/sisu", "/xsts", "/pf/{title}", "/discovery",
    };

    for (size_t index = 0; index < 7; ++index) {
        snprintf(addresses[index], sizeof(addresses[index]), "http://127.0.0.1:%u%s", doubles.port, paths[index]);
    }

    endpoints = (nethernet_xbox_endpoints){
        .live_device_code = addresses[0],
        .live_token = addresses[1],
        .device_authenticate = addresses[2],
        .sisu_authorize = addresses[3],
        .xsts_authorize = addresses[4],
        .playfab = addresses[5],
        .discovery = addresses[6],
        .session_directory = NULL,
        .real_time_activity = NULL,
    };
}

void tearDown(void)
{
    nethernet_http_server_close(server);

    for (int round = 0; round < 20; ++round) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 1));
    }

    nethernet_runtime_destroy(runtime);
}

static void run_until(const int *counter, const int target)
{
    for (const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 10000;
         *counter < target && nethernet_monotonic_clock_now_ms() < deadline;) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
    }

    TEST_ASSERT_TRUE(*counter >= target);
}

static nethernet_xbox_account *start_account_with(account_watch *watch, const char *refresh_token, const bool codes)
{
    nethernet_xbox_account_config config;
    nethernet_xbox_account_config_init(&config);
    config.endpoints = &endpoints;
    config.refresh_token = refresh_token;
    config.request_timeout_ms = 5000;
    const nethernet_xbox_account_events events = {
        .on_device_code = codes ? on_device_code : NULL,
        .on_refresh_token = on_refresh_token,
        .on_ready = on_ready,
        .on_signed_out = on_signed_out,
        .on_closed = on_closed,
        .user = watch,
    };
    nethernet_xbox_account *account = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_xbox_account_create(runtime, &config, &events, &account));

    return account;
}

static nethernet_xbox_account *start_account(account_watch *watch, const char *refresh_token)
{
    return start_account_with(watch, refresh_token, true);
}

/* Lets the time of the next renewal or retry come now, and waits until the refresh was answered. */
static void renew_now(nethernet_xbox_account *account)
{
    const int refreshes = doubles.refreshes;
    nethernet_timer_wheel *timers = nethernet_worker_timers(account->worker);
    nethernet_timer_wheel_cancel(timers, &account->timer);
    nethernet_timer_wheel_arm(timers, &account->timer, nethernet_monotonic_clock_now_ms());
    run_until(&doubles.refreshes, refreshes + 1);

    for (int round = 0; round < 40; ++round) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
    }
}

static void close_account(nethernet_xbox_account *account, account_watch *watch)
{
    nethernet_xbox_account_close(account);
    run_until(&watch->closed, 1);
}

static void test_device_code_sign_in(void)
{
    static account_watch watch;
    watch = (account_watch){0};
    nethernet_xbox_account *account = start_account(&watch, NULL);
    run_until(&watch.ready, 1);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, watch.status);
    TEST_ASSERT_EQUAL_INT(1, watch.codes);
    TEST_ASSERT_EQUAL_STRING("ABCD-1234", watch.user_code);
    TEST_ASSERT_EQUAL_INT(2, doubles.polls);
    TEST_ASSERT_EQUAL_STRING("RT1", watch.refresh_token);
    TEST_ASSERT_EQUAL_STRING("2535400000000001", watch.xuid);
    TEST_ASSERT_EQUAL_STRING("Steve", watch.gamertag);
    TEST_ASSERT_EQUAL_INT(3, doubles.signed_requests);
    TEST_ASSERT_TRUE(doubles.playfab_token_seen);
    TEST_ASSERT_TRUE(doubles.minecraft_ticket_seen);
    close_account(account, &watch);
}

/* The first answer of any service corrects the clock before a request is signed. */
static void test_signatures_follow_the_clock_of_the_services(void)
{
    static account_watch watch;
    watch = (account_watch){0};
    doubles.clock_ahead_s = 7200;
    doubles.date_on_live = true;
    nethernet_xbox_account *account = start_account(&watch, "RT0");
    run_until(&watch.ready, 1);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, watch.status);
    TEST_ASSERT_EQUAL_INT(3, doubles.accepted_signatures);
    TEST_ASSERT_EQUAL_INT(0, doubles.refused_signatures);
    close_account(account, &watch);
}

/* Without an earlier answer the first signature is refused; its Date header corrects the clock and it is retried. */
static void test_refused_signature_is_retried_with_the_corrected_clock(void)
{
    static account_watch watch;
    watch = (account_watch){0};
    doubles.clock_ahead_s = -86400;
    nethernet_xbox_account *account = start_account(&watch, "RT0");
    run_until(&watch.ready, 1);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, watch.status);
    TEST_ASSERT_EQUAL_INT(1, doubles.refused_signatures);
    TEST_ASSERT_EQUAL_INT(3, doubles.accepted_signatures);
    TEST_ASSERT_EQUAL_INT(1, doubles.device_tokens);
    close_account(account, &watch);
}

static void test_refresh_token_sign_in_and_fallback(void)
{
    static account_watch watch;
    watch = (account_watch){0};
    nethernet_xbox_account *account = start_account(&watch, "RT0");
    run_until(&watch.ready, 1);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, watch.status);
    TEST_ASSERT_EQUAL_INT(0, watch.codes);
    TEST_ASSERT_EQUAL_INT(1, doubles.refreshes);
    TEST_ASSERT_EQUAL_STRING("RT2", watch.refresh_token);
    close_account(account, &watch);

    watch = (account_watch){0};
    doubles.refresh_refused = true;
    account = start_account(&watch, "BAD");
    run_until(&watch.ready, 1);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, watch.status);
    TEST_ASSERT_EQUAL_INT(1, watch.codes);
    close_account(account, &watch);
}

static void test_a_refused_renewal_signs_out(void)
{
    static account_watch watch;
    watch = (account_watch){0};
    nethernet_xbox_account *account = start_account_with(&watch, "RT0", false);
    run_until(&watch.ready, 1);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, watch.status);
    doubles.refresh_error = "invalid_grant";
    renew_now(account);
    TEST_ASSERT_EQUAL_INT(1, watch.signed_out);
    TEST_ASSERT_EQUAL_INT(1, watch.ready);
    /* Nobody would see a code. */
    TEST_ASSERT_EQUAL_INT(0, doubles.code_requests);
    TEST_ASSERT_EQUAL_INT(NETHERNET_XBOX_STAGE_IDLE, account->stage);
    TEST_ASSERT_EQUAL_STRING("", account->live.refresh_token);
    close_account(account, &watch);

    watch = (account_watch){0};
    doubles.refresh_error = NULL;
    account = start_account(&watch, "RT0");
    run_until(&watch.ready, 1);
    doubles.refresh_error = "invalid_grant";
    renew_now(account);
    TEST_ASSERT_EQUAL_INT(1, watch.signed_out);
    TEST_ASSERT_EQUAL_INT(1, watch.codes);
    close_account(account, &watch);
}

static void test_other_errors_keep_the_refresh_token(void)
{
    static account_watch watch;
    watch = (account_watch){0};
    nethernet_xbox_account *account = start_account(&watch, "RT0");
    run_until(&watch.ready, 1);
    doubles.refresh_error = "temporarily_unavailable";
    renew_now(account);
    TEST_ASSERT_EQUAL_INT(0, watch.signed_out);
    TEST_ASSERT_EQUAL_INT(0, watch.codes);
    TEST_ASSERT_EQUAL_STRING("RT2", account->live.refresh_token);

    doubles.refresh_error = NULL;
    renew_now(account);
    TEST_ASSERT_EQUAL_INT(0, watch.signed_out);
    TEST_ASSERT_EQUAL_INT(NETHERNET_XBOX_STAGE_IDLE, account->stage);
    close_account(account, &watch);
}

/* These texts become part of header lines. */
static void test_tokens_hold_no_line_ends(void)
{
    static nethernet_xbox_token token;
    static nethernet_minecraft_token minecraft;
    static const char good[] = "{\"Token\":\"a\",\"NotAfter\":\"2099-01-01T00:00:00Z\",\"DisplayClaims\":{\"xui\":"
                               "[{\"uhs\":\"u\"}]}}";
    static const char bad_token[] = "{\"Token\":\"a\\r\\nX-Evil: 1\",\"NotAfter\":\"2099-01-01T00:00:00Z\"}";
    static const char bad_hash[] = "{\"Token\":\"a\",\"NotAfter\":\"2099-01-01T00:00:00Z\",\"DisplayClaims\":{\"xui\":"
                                   "[{\"uhs\":\"u\\r\\nX-Evil: 1\"}]}}";
    static const char bad_header[] = "{\"result\":{\"authorizationHeader\":\"MCToken\\nX-Evil: 1\",\"validUntil\":"
                                     "\"2099-01-01T00:00:00Z\",\"treatments\":[]}}";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_xbox_token_read(good, strlen(good), &token));
    TEST_ASSERT_EQUAL_STRING("u", token.user_hash);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_xbox_token_read(bad_token, strlen(bad_token), &token));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_xbox_token_read(bad_hash, strlen(bad_hash), &token));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_minecraft_token_read(bad_header, strlen(bad_header), &minecraft));
}

static void test_invalid_settings(void)
{
    nethernet_xbox_account_config config;
    nethernet_xbox_account_config_init(&config);
    const nethernet_xbox_account_events events = {
        .on_device_code = NULL,
        .on_refresh_token = NULL,
        .on_ready = on_ready,
        .on_closed = on_closed,
        .user = NULL,
    };
    nethernet_xbox_account *account = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_xbox_account_create(runtime, &config, &events, &account));
    TEST_ASSERT_NULL(account);
    config.refresh_token = "";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_xbox_account_create(runtime, &config, &events, &account));
    TEST_ASSERT_NULL(account);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_signature_verifies_with_the_proof_key);
    RUN_TEST(test_clock_follows_the_date_of_the_services);
    RUN_TEST(test_device_code_sign_in);
    RUN_TEST(test_signatures_follow_the_clock_of_the_services);
    RUN_TEST(test_refused_signature_is_retried_with_the_corrected_clock);
    RUN_TEST(test_refresh_token_sign_in_and_fallback);
    RUN_TEST(test_a_refused_renewal_signs_out);
    RUN_TEST(test_other_errors_keep_the_refresh_token);
    RUN_TEST(test_tokens_hold_no_line_ends);
    RUN_TEST(test_invalid_settings);

    return UNITY_END();
}
