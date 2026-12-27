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
 * @file test_xbox_signaling.c
 * @brief End-to-end test of the Xbox form: sign-in, signaling relay, session publishing and a dial with a service
 * identity, against local doubles of every service.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "nethernet/dial.h"
#include "nethernet/listener.h"
#include "nethernet/xbox_dial.h"
#include "api/listener/listener_record.h"
#include "api/session/session_control.h"
#include "core/concurrency/atomic.h"
#include "core/encoding/base64.h"
#include "core/json/json_reader.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/runtime_access.h"
#include "platform/runtime/worker.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/verification_key.h"
#include "security/identity/identity_assertion.h"
#include "security/jose/jwk.h"
#include "security/jose/jws.h"
#include "signaling/xbox/service/xbox_signaling_message.h"
#include "web/http/http_server.h"
#include "test_stun_server.h"
#include "test_turn_server.h"
#include "test_websocket_server.h"
#include "unity.h"
#include "worker_check.h"

/* Doubles run on their own runtime, polled by the test thread while it waits. */
typedef struct doubles {
    nethernet_runtime *runtime;
    nethernet_http_server *http;
    test_websocket_server *signaling;
    test_websocket_server *rta;
    uint16_t port;
    nethernet_signing_key service_key;
    int tokens_issued;
    int sessions_written;
    int handles_written;
    int signed_sessions;
    int signed_handles;
    int signed_rta;
    size_t proof_count;
    uint8_t proof_x[4][32];
    uint8_t proof_y[4][32];
    bool session_has_network_id;
    bool session_has_connection;
    char session_body[4096];
    int relayed;
    test_stun_server *stun;
    int host_reflexive;
    int guest_reflexive;
    int host_relayed;
    test_turn_server *turn;
    int accounts_started;
    int credential_calls;
    int pings;
    int callback_replies;
    int deliveries;
    int undelivered;
    int64_t next_request;
    char host_messaging_id[40];
} doubles;

static doubles services;

/* Protocol the listener and the dial of the running test speak with the signaling double. */
static nethernet_xbox_signaling_protocol signaling_protocol;

/* Messaging IDs the double gives to the accounts, by order of sign-in. */
#define MESSAGING_ID_FORMAT "00000000-0000-4000-8000-00000000000%d"

static void respond_json(nethernet_http_exchange *exchange, const uint16_t status, const char *body)
{
    nethernet_http_exchange_respond(exchange, status, "application/json", body, strlen(body));
}

static bool body_contains(const nethernet_http_message *request, const char *text)
{
    char copy[8192];
    const size_t size = request->body_size < sizeof(copy) - 1 ? request->body_size : sizeof(copy) - 1;
    memcpy(copy, request->body, size);
    copy[size] = '\0';

    return strstr(copy, text) != NULL;
}

/* Reads a base64url coordinate of the proof key the device request carries. */
static void proof_coordinate(const char *body, const char *name, uint8_t out[32])
{
    const char *start = strstr(body, name);
    TEST_ASSERT_NOT_NULL(start);
    start += strlen(name);
    const char *end = strchr(start, '"');
    TEST_ASSERT_NOT_NULL(end);
    size_t size = 0;
    TEST_ASSERT_TRUE(nethernet_base64_decode(start, (size_t)(end - start), NETHERNET_BASE64_URL, out, 32, &size));
    TEST_ASSERT_EQUAL_size_t(32, size);
}

static void capture_proof_key(const nethernet_http_message *request)
{
    char body[2048];
    const size_t size = request->body_size < sizeof(body) - 1 ? request->body_size : sizeof(body) - 1;
    memcpy(body, request->body, size);
    body[size] = '\0';
    TEST_ASSERT_TRUE(services.proof_count < 4);
    proof_coordinate(body, "\"x\":\"", services.proof_x[services.proof_count]);
    proof_coordinate(body, "\"y\":\"", services.proof_y[services.proof_count]);
    services.proof_count++;
}

/* Checks a Signature header against the proof key of the device, as Xbox Live does. */
static bool signature_verifies(const char *signature, const size_t signature_size, const char *method,
                               const char *target, const char *authorization, const void *body, const size_t body_size)
{
    uint8_t decoded[80];
    size_t size = 0;
    static uint8_t message[16384];
    size_t length = 0;

    if (signature == NULL ||
        !nethernet_base64_decode(signature, signature_size, NETHERNET_BASE64_STANDARD, decoded, sizeof(decoded),
                                 &size) || size != 76) {
        return false;
    }

    const struct {
        const void *data;
        size_t size;
    } parts[] = {
        {.data = decoded, .size = 4},
        {.data = decoded + 4, .size = 8},
        {.data = method, .size = strlen(method)},
        {.data = target, .size = strlen(target)},
        {.data = authorization, .size = strlen(authorization)},
        {.data = body, .size = body_size},
    };

    for (size_t index = 0; index < sizeof(parts) / sizeof(parts[0]); ++index) {
        TEST_ASSERT_TRUE(length + parts[index].size + 1 <= sizeof(message));

        if (parts[index].size > 0) {
            memcpy(message + length, parts[index].data, parts[index].size);
        }

        length += parts[index].size;
        message[length++] = 0;
    }

    bool verified = false;

    /* Each account signs with the key of its own device. */
    for (size_t index = 0; index < services.proof_count && !verified; ++index) {
        nethernet_verification_key verifier;
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_verification_key_import_ec(&verifier, NETHERNET_SIGNATURE_ES256,
                                                                   services.proof_x[index], services.proof_y[index],
                                                                   32));
        verified = nethernet_verification_key_verify(&verifier, message, length, decoded + 12, 64);
        nethernet_verification_key_destroy(&verifier);
    }

    return verified;
}

static bool request_signature_verifies(const nethernet_http_message *request, const char *method)
{
    const nethernet_text_view signature = nethernet_http_message_header(request, "Signature");
    const nethernet_text_view authorization = nethernet_http_message_header(request, "Authorization");
    char target[512];
    char token[256];

    return nethernet_text_view_copy(request->target, target, sizeof(target)) &&
           nethernet_text_view_copy(authorization, token, sizeof(token)) &&
           signature_verifies(signature.data, signature.size, method, target, token, request->body, request->body_size);
}

static bool target_starts(const nethernet_http_message *request, const char *prefix)
{
    return request->target.size >= strlen(prefix) && memcmp(request->target.data, prefix, strlen(prefix)) == 0;
}

/* Signs a multiplayer token whose "cpk" is the key the client sent. */
static void issue_multiplayer_token(nethernet_http_exchange *exchange, const nethernet_http_message *request)
{
    char body[512];
    const size_t size = request->body_size < sizeof(body) - 1 ? request->body_size : sizeof(body) - 1;
    memcpy(body, request->body, size);
    body[size] = '\0';
    const char *start = strstr(body, "\"publicKey\":\"");
    TEST_ASSERT_NOT_NULL(start);
    start += strlen("\"publicKey\":\"");
    const char *end = strchr(start, '"');
    TEST_ASSERT_NOT_NULL(end);
    const long long expires = time(NULL) + 3600;
    char claims[1024];
    snprintf(claims, sizeof(claims),
             "{\"aud\":\"" NETHERNET_IDENTITY_MULTIPLAYER_AUDIENCE "\",\"cpk\":\"%.*s\",\"exp\":%lld,"
             "\"iss\":\"http://127.0.0.1:%u/\",\"xid\":\"2535400000000002\",\"xname\":\"Alex\"}",
             (int)(end - start), start, expires, services.port);
    static char token[4096];
    size_t token_size = 0;
    TEST_ASSERT_EQUAL_INT(
        NETHERNET_STATUS_OK,
        nethernet_jws_sign(nethernet_runtime_allocator(services.runtime), &services.service_key,
                           "{\"alg\":\"ES384\",\"kid\":\"svc\"}", claims, strlen(claims), false,
                           (nethernet_text_output){.buffer = token, .capacity = sizeof(token), .size = &token_size}));
    static char reply[4200];
    snprintf(reply, sizeof(reply), "{\"result\":{\"issuedAt\":\"2026-01-01T00:00:00Z\",\"signedToken\":\"%s\"}}",
             token);
    services.tokens_issued++;
    respond_json(exchange, 200, reply);
}

static void handle_sign_in(nethernet_http_exchange *exchange, const nethernet_http_message *request)
{
    static const char claims[] =
        "\"NotAfter\":\"2099-01-01T00:00:00Z\",\"DisplayClaims\":{\"xui\":[{\"uhs\":\"UHS\",\"xid\":"
        "\"2535400000000001\",\"gtg\":\"Host\"}]}";
    char body[1024];

    if (nethernet_text_view_equals(request->target, "/live/token")) {
        respond_json(exchange, 200, "{\"access_token\":\"AT\",\"refresh_token\":\"RT\",\"expires_in\":3600}");
    } else if (nethernet_text_view_equals(request->target, "/device")) {
        capture_proof_key(request);
        respond_json(exchange, 200, "{\"Token\":\"DT\",\"NotAfter\":\"2099-01-01T00:00:00Z\"}");
    } else if (nethernet_text_view_equals(request->target, "/sisu")) {
        snprintf(body, sizeof(body),
                 "{\"UserToken\":{\"Token\":\"UT\",%s},\"TitleToken\":{\"Token\":\"TT\",%s},"
                 "\"AuthorizationToken\":{\"Token\":\"XT\",%s}}",
                 claims, claims, claims);
        respond_json(exchange, 200, body);
    } else if (nethernet_text_view_equals(request->target, "/xsts")) {
        snprintf(body, sizeof(body), "{\"Token\":\"PX\",%s}", claims);
        respond_json(exchange, 200, body);
    } else if (nethernet_text_view_equals(request->target, "/discovery")) {
        snprintf(
            body, sizeof(body),
            "{\"result\":{\"serviceEnvironments\":{\"auth\":{\"prod\":{\"serviceUri\":\"http://127.0.0.1:%u/auth\","
            "\"issuer\":\"http://127.0.0.1:%u/\",\"playFabTitleId\":\"20CA2\"}},\"signaling\":{\"prod\":"
            "{\"serviceUri\":\"ws://127.0.0.1:%u\"}}}}}",
            services.port, services.port, test_websocket_server_port(services.signaling));
        respond_json(exchange, 200, body);
    } else if (target_starts(request, "/pf/")) {
        respond_json(exchange, 200, "{\"code\":200,\"data\":{\"SessionTicket\":\"ST\",\"PlayFabId\":\"PF\"}}");
    } else if (nethernet_text_view_equals(request->target, "/auth/api/v1.0/session/start")) {
        /* Each sign-in gets a token whose claims name its own messaging ID; the signature tells the accounts
         * apart for the double. */
        char claims_text[96];
        char encoded[160];
        const int account = ++services.accounts_started;
        TEST_ASSERT_TRUE(account <= 9);
        const int claims_size =
            snprintf(claims_text, sizeof(claims_text), "{\"pmid\":\"" MESSAGING_ID_FORMAT "\"}", account);
        encoded[nethernet_base64_encode(claims_text, (size_t)claims_size, NETHERNET_BASE64_URL, encoded,
                                        sizeof(encoded) - 1)] =
            '\0';
        snprintf(body, sizeof(body),
                 "{\"result\":{\"authorizationHeader\":\"MCToken a.%s.s%d\","
                 "\"validUntil\":\"2099-01-01T00:00:00Z\"}}",
                 encoded, account);
        respond_json(exchange, 200, body);
    } else {
        nethernet_http_exchange_respond(exchange, 404, NULL, NULL, 0);
    }
}

static void handle(void *context, nethernet_http_exchange *exchange, const nethernet_http_message *request)
{
    (void)context;

    if (nethernet_text_view_equals(request->target, "/auth/api/v1.0/multiplayer/session/start")) {
        TEST_ASSERT_EQUAL_STRING_LEN("MCToken a.", nethernet_http_message_header(request, "Authorization").data, 10);
        issue_multiplayer_token(exchange, request);
    } else if (target_starts(request, "/sd/serviceconfigs/4fc10100-5f7a-4470-899b-280835760c07/sessionTemplates/"
                                      "MinecraftLobby/sessions/")) {
        services.sessions_written++;
        services.signed_sessions += request_signature_verifies(request, "PUT") ? 1 : 0;
        services.session_has_network_id = body_contains(request, "\"NetherNetId\":777");
        const char *messaging_id = body_contains(request, "\"ConnectionType\":7") && request->body_size > 0
                                       ? strstr((const char *)request->body, "\"PmsgId\":\"")
                                       : NULL;

        if (messaging_id != NULL) {
            snprintf(services.host_messaging_id, sizeof(services.host_messaging_id), "%.36s",
                     messaging_id + strlen("\"PmsgId\":\""));
        }

        services.session_has_connection = body_contains(request, "\"connection\":\"CONN-1\"");
        const size_t size = request->body_size < sizeof(services.session_body) - 1 ? request->body_size
                                                                                   : sizeof(services.session_body) - 1;
        memcpy(services.session_body, request->body, size);
        services.session_body[size] = '\0';
        respond_json(exchange, 201, "{}");
    } else if (nethernet_text_view_equals(request->target, "/sd/handles")) {
        services.handles_written += body_contains(request, "\"type\":\"activity\"") ? 1 : 0;
        services.signed_handles += request_signature_verifies(request, "POST") ? 1 : 0;
        respond_json(exchange, 201, "{}");
    } else {
        handle_sign_in(exchange, request);
    }
}

/* Returns the messaging ID of a connection of the JSON-RPC protocol, read from the signature of its token. */
static bool messaging_peer_id(const test_websocket_peer *peer, char *out, const size_t capacity)
{
    const char *request = test_websocket_peer_request(peer);
    const char *authorization = strstr(request, "Authorization: MCToken a.");
    const char *signature = authorization != NULL ? strstr(authorization, ".s") : NULL;

    if (strncmp(request, "GET /ws/v1.0/messaging/connect ", 31) != 0 || signature == NULL) {
        return false;
    }

    snprintf(out, capacity, MESSAGING_ID_FORMAT, signature[2] - '0');

    return true;
}

typedef struct messaging_search {
    const char *messaging_id;
    test_websocket_peer *found;
} messaging_search;

static void messaging_find(test_websocket_peer *peer, void *context)
{
    messaging_search *search = context;
    char id[40];

    if (messaging_peer_id(peer, id, sizeof(id)) && strcmp(id, search->messaging_id) == 0) {
        search->found = peer;
    }
}

static void messaging_count(const char *from, const char *inner)
{
    const bool from_host = strcmp(from, services.host_messaging_id) == 0;

    if (strstr(inner, "Signaling_DeliveryNotification_V1_0") != NULL) {
        services.deliveries++;

        return;
    }

    TEST_ASSERT_NOT_NULL(strstr(inner, "Signaling_WebRtc_v1_0"));
    TEST_ASSERT_NOT_NULL(strstr(inner, "\"netherNetId\":\""));

    if (strstr(inner, "typ srflx") != NULL && strstr(inner, "203.0.113.7 40000") != NULL) {
        *(from_host ? &services.host_reflexive : &services.guest_reflexive) += 1;
    }

    if (strstr(inner, "typ relay") != NULL && from_host) {
        services.host_relayed++;
    }

    services.relayed++;
}

/* Serves the JSON-RPC protocol as the player messaging service does: pings, relay credentials and envelopes. */
static void messaging_serve(test_websocket_peer *peer, const char *data, const size_t size)
{
    static nethernet_json_token tokens[512];
    static char inner[65536];
    static char frame[140000];
    nethernet_json_document document;
    char method[64];
    char from[40];
    char to[40];
    char message_id[40];
    int64_t id = 0;
    size_t length = 0;
    TEST_ASSERT_TRUE(messaging_peer_id(peer, from, sizeof(from)));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_json_parse(data, size, tokens, 512, &document));
    TEST_ASSERT_NOT_NULL(strstr(data, "\"jsonrpc\":\"2.0\""));
    const size_t name = nethernet_json_member(&document, 0, "method");

    if (name == SIZE_MAX) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_JSON_NULL,
                              nethernet_json_type_of(&document, nethernet_json_member(&document, 0, "result")));
        services.callback_replies++;

        return;
    }

    TEST_ASSERT_TRUE(nethernet_json_string(&document, name, method, sizeof(method), &length));
    TEST_ASSERT_TRUE(nethernet_json_integer(&document, nethernet_json_member(&document, 0, "id"), &id));
    const size_t params = nethernet_json_member(&document, 0, "params");
    TEST_ASSERT_EQUAL_INT(NETHERNET_JSON_OBJECT, nethernet_json_type_of(&document, params));

    if (strcmp(method, "System_Ping_v1_0") == 0) {
        services.pings++;
        snprintf(frame, sizeof(frame), "{\"jsonrpc\":\"2.0\",\"id\":%lld,\"result\":null}", (long long)id);
        test_websocket_server_send(peer, frame);

        return;
    }

    if (strcmp(method, "Signaling_TurnAuth_v1_0") == 0) {
        services.credential_calls++;
        snprintf(frame, sizeof(frame),
                 "{\"jsonrpc\":\"2.0\",\"id\":%lld,\"result\":{\"ExpirationInSeconds\":3600,"
                 "\"TurnAuthServers\":[{\"Username\":\"u\",\"Password\":\"p\","
                 "\"Urls\":[\"stun:127.0.0.1:%u\",\"turns:127.0.0.1:%u\"]},"
                 "{\"Username\":\"" TEST_TURN_USERNAME "\",\"Password\":\"" TEST_TURN_PASSWORD
                 "\",\"Urls\":[\"turn:127.0.0.1:%u?transport=udp\"]}]}}",
                 (long long)id, test_stun_server_port(services.stun), test_stun_server_port(services.stun),
                 test_turn_server_port(services.turn));
        test_websocket_server_send(peer, frame);

        return;
    }

    TEST_ASSERT_EQUAL_STRING("Signaling_SendClientMessage_v1_0", method);
    const size_t message = nethernet_json_member(&document, params, "message");
    TEST_ASSERT_TRUE(nethernet_json_string(&document, nethernet_json_member(&document, params, "toPlayerId"), to,
                                           sizeof(to), &length));
    TEST_ASSERT_TRUE(nethernet_json_string(&document, nethernet_json_member(&document, params, "messageId"), message_id,
                                           sizeof(message_id), &length));
    TEST_ASSERT_EQUAL_size_t(36, length);
    TEST_ASSERT_TRUE(nethernet_json_string(&document, message, inner, sizeof(inner), &length));
    messaging_count(from, inner);
    snprintf(frame, sizeof(frame), "{\"jsonrpc\":\"2.0\",\"id\":%lld,\"result\":null}", (long long)id);
    test_websocket_server_send(peer, frame);
    messaging_search search = {.messaging_id = to, .found = NULL};
    test_websocket_server_each(services.signaling, messaging_find, &search);

    if (search.found == NULL) {
        /* The service answers the sender with an error that carries the ID of the lost message. */
        services.undelivered++;
        snprintf(frame, sizeof(frame),
                 "{\"jsonrpc\":\"2.0\",\"id\":%lld,\"method\":\"Signaling_ReceiveMessage_v1_0\",\"params\":"
                 "[{\"From\":\"%s\",\"Message\":\"{\\\"Code\\\":1,\\\"Message\\\":\\\"Player not found\\\"}\","
                 "\"Id\":\"%s\"}]}",
                 (long long)++services.next_request, to, message_id);
        test_websocket_server_send(peer, frame);

        return;
    }

    /* The escaped text of the message travels as it came; requests alternate the two shapes of "params". */
    const nethernet_json_token *raw = &document.tokens[message];
    const bool single = ++services.next_request % 2 == 0;
    snprintf(frame, sizeof(frame),
             "{\"jsonrpc\":\"2.0\",\"id\":%lld,\"method\":\"Signaling_ReceiveMessage_v1_0\",\"params\":"
             "%s{\"From\":\"%s\",\"Message\":\"%.*s\",\"Id\":\"%s\"}%s}",
             (long long)services.next_request, single ? "" : "[", from, (int)raw->length, data + raw->start, message_id,
             single ? "" : "]");
    test_websocket_server_send(search.found, frame);
}

typedef struct relay_search {
    const char *network_id;
    test_websocket_peer *found;
} relay_search;

static void relay_find(test_websocket_peer *peer, void *context)
{
    relay_search *search = context;
    char path[128];
    snprintf(path, sizeof(path), "GET /ws/v1.0/signaling/%s HTTP/1.1", search->network_id);

    if (strncmp(test_websocket_peer_request(peer), path, strlen(path)) == 0) {
        search->found = peer;
    }
}

/* Relays signals between connected network IDs, as the signaling service does. */
static void signaling_relay(void *context, test_websocket_peer *peer, const char *data, const size_t size)
{
    (void)context;
    static char text[65536];
    nethernet_signaling_message message;
    char to[80] = {0};
    const char *to_start = strstr(data, "\"To\":\"");

    if (strncmp(test_websocket_peer_request(peer), "GET /ws/v1.0/messaging/", 23) == 0) {
        messaging_serve(peer, data, size);

        return;
    }

    if (nethernet_signaling_message_read(data, size, text, sizeof(text), &message) != NETHERNET_STATUS_OK ||
        message.type != 1 || to_start == NULL) {
        return;
    }

    to_start += 6;
    const char *to_end = strchr(to_start, '"');
    TEST_ASSERT_NOT_NULL(to_end);
    snprintf(to, sizeof(to), "%.*s", (int)(to_end - to_start), to_start);
    const char *path = test_websocket_peer_request(peer) + strlen("GET /ws/v1.0/signaling/");
    const char *path_end = strchr(path, ' ');
    TEST_ASSERT_NOT_NULL(path_end);
    char from[80];
    snprintf(from, sizeof(from), "%.*s", (int)(path_end - path), path);
    relay_search search = {.network_id = to, .found = NULL};
    test_websocket_server_each(services.signaling, relay_find, &search);

    if (search.found == NULL) {
        return;
    }

    if (strstr(text, "typ srflx") != NULL && strstr(text, "203.0.113.7 40000") != NULL) {
        *(strcmp(from, "777") == 0 ? &services.host_reflexive : &services.guest_reflexive) += 1;
    }

    if (strstr(text, "typ relay") != NULL && strcmp(from, "777") == 0) {
        services.host_relayed++;
    }

    static char forwarded[70000];
    const size_t forwarded_size = nethernet_signaling_message_write(NETHERNET_SIGNALING_MESSAGE_SIGNAL, to, text,
                                                                    message.text_size, "id", forwarded,
                                                                    sizeof(forwarded));
    const char *type = strstr(forwarded, "\"To\":\"");
    TEST_ASSERT_NOT_NULL(type);
    char rewritten[70100];
    snprintf(rewritten, sizeof(rewritten), "{\"From\":\"%s\",%s", from, forwarded + 1);
    (void)forwarded_size;
    services.relayed++;
    test_websocket_server_send(search.found, rewritten);
}

static void rta_answer(void *context, test_websocket_peer *peer, const char *data, const size_t size)
{
    (void)context;
    unsigned int sequence = 0;
    TEST_ASSERT_TRUE(size > 4);
    TEST_ASSERT_EQUAL_INT(1, sscanf(data, "[1,%u,", &sequence));
    TEST_ASSERT_NOT_NULL(strstr(test_websocket_peer_request(peer), "Sec-WebSocket-Protocol: rta.xboxlive.com.V2"));
    TEST_ASSERT_NOT_NULL(strstr(test_websocket_peer_request(peer), "Authorization: XBL3.0 x=UHS;XT"));
    const char *signature = strstr(test_websocket_peer_request(peer), "Signature: ");
    TEST_ASSERT_NOT_NULL(signature);
    signature += strlen("Signature: ");
    const char *signature_end = strstr(signature, "\r\n");
    TEST_ASSERT_NOT_NULL(signature_end);
    services.signed_rta += signature_verifies(signature, (size_t)(signature_end - signature), "GET", "/connect",
                                              "XBL3.0 x=UHS;XT", NULL, 0)
                               ? 1
                               : 0;
    char reply[128];
    snprintf(reply, sizeof(reply), "[1,%u,0,1,{\"ConnectionId\":\"CONN-1\"}]", sequence);
    test_websocket_server_send(peer, reply);
}

/* The service hands relay credentials to every connection: a STUN address, a TLS address that is skipped and a TURN
 * server over UDP. */
static void send_credentials(test_websocket_peer *peer)
{
    char message[1024];

    if (signaling_protocol == NETHERNET_XBOX_SIGNALING_JSON_RPC) {
        /* The connections ask for their credentials themselves. */

        return;
    }

    snprintf(message, sizeof(message),
             "{\"Type\":2,\"From\":\"Server\",\"Message\":\"{\\\"ExpirationInSeconds\\\":3600,"
             "\\\"TurnAuthServers\\\":[{\\\"Username\\\":\\\"u\\\",\\\"Password\\\":\\\"p\\\","
             "\\\"Urls\\\":[\\\"stun:127.0.0.1:%u\\\",\\\"turns:127.0.0.1:%u\\\"]},"
             "{\\\"Username\\\":\\\"" TEST_TURN_USERNAME "\\\",\\\"Password\\\":\\\"" TEST_TURN_PASSWORD
             "\\\",\\\"Urls\\\":[\\\"turn:127.0.0.1:%u?transport=udp\\\"]}]}\"}",
             test_stun_server_port(services.stun), test_stun_server_port(services.stun),
             test_turn_server_port(services.turn));
    test_websocket_server_send(peer, message);
}

static void services_poll(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(services.runtime, 1));
}

static bool wait_flag(const nethernet_atomic_u32 *flag)
{
    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 20000;

    while (nethernet_atomic_u32_load(flag) == 0 && nethernet_monotonic_clock_now_ms() < deadline) {
        services_poll();
    }

    return nethernet_atomic_u32_load(flag) != 0;
}

/** @brief Asks a listener worker whether its session port holds an allocation. */
typedef struct relay_probe {
    nethernet_worker_task task;   /**< Queue entry; first member. */
    nethernet_session_port *port; /**< Port of the worker. */
    nethernet_atomic_u32 done;    /**< The worker answered. */
    nethernet_atomic_u32 relayed; /**< The port has a relayed candidate. */
} relay_probe;

static void relay_probe_run(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    relay_probe *probe = (relay_probe *)task;
    nethernet_ice_candidate candidate;
    nethernet_atomic_u32_store(&probe->relayed,
                               nethernet_session_port_relayed_candidate(probe->port, &candidate) ? 1u : 0u);
    nethernet_atomic_u32_store(&probe->done, 1);
}

/* The ports take their allocations on their own workers; a join that arrives first is refused by a relay-only host. */
static bool listener_ports_relayed(nethernet_listener *relay_listener)
{
    for (uint32_t index = 0; index < relay_listener->slot_count; ++index) {
        static relay_probe probe;
        probe = (relay_probe){0};
        probe.port = relay_listener->slots[index].port;
        probe.task.run = relay_probe_run;
        nethernet_worker_post(relay_listener->slots[index].worker, &probe.task);

        if (!wait_flag(&probe.done) || nethernet_atomic_u32_load(&probe.relayed) == 0) {
            return false;
        }
    }

    return true;
}

typedef struct side {
    nethernet_atomic_u32 opened;
    nethernet_atomic_u32 closed;
    nethernet_atomic_u32 messages;
    nethernet_atomic_pointer session;
} side;

static side host;
static side guest;
static side stray;
static nethernet_atomic_u32 ready_accounts;
static nethernet_atomic_u32 accounts_closed;
static nethernet_atomic_u32 listener_ready;
static nethernet_atomic_u32 listener_closed;
static nethernet_atomic_u32 verified_join;
static char join_claims[512];

static size_t host_candidate_count;
static nethernet_ice_candidate_type host_candidate_type;

static void on_open(nethernet_session *session, void *user)
{
    side *self = user;

    if (self == &host) {
        nethernet_ice_candidate candidates[NETHERNET_SESSION_PORT_CANDIDATE_LIMIT];
        host_candidate_count = nethernet_session_local_candidates(session, candidates,
                                                                  NETHERNET_SESSION_PORT_CANDIDATE_LIMIT);
        host_candidate_type = host_candidate_count > 0 ? candidates[0].type : NETHERNET_ICE_CANDIDATE_HOST;
    }

    nethernet_session_retain(session);
    nethernet_atomic_pointer_store(&self->session, session);
    nethernet_atomic_u32_store(&self->opened, 1);

    if (self == &guest) {
        TEST_WORKER_CHECK((NETHERNET_STATUS_OK) ==
                          (nethernet_session_send(session, NETHERNET_CHANNEL_RELIABLE, "via xbox", 8)));
    }
}

static void on_message(nethernet_session *session, const nethernet_channel channel, const uint8_t *data,
                       const size_t size, void *user)
{
    (void)session;
    (void)channel;
    (void)data;
    (void)size;
    side *self = user;
    nethernet_atomic_u32_fetch_add(&self->messages, 1);
}

static void on_closed(nethernet_session *session, const nethernet_close_reason reason, void *user)
{
    (void)session;
    (void)reason;
    side *self = user;
    nethernet_atomic_u32_store(&self->closed, 1);
}

static void account_ready(nethernet_xbox_account *account, const nethernet_status status,
                          const nethernet_xbox_profile *profile, void *user)
{
    (void)account;
    (void)profile;
    (void)user;
    TEST_WORKER_CHECK((NETHERNET_STATUS_OK) == (status));
    nethernet_atomic_u32_fetch_add(&ready_accounts, 1);
}

static void account_closed(nethernet_xbox_account *account, void *user)
{
    (void)account;
    (void)user;
    nethernet_atomic_u32_fetch_add(&accounts_closed, 1);
}

static void on_listener_ready(nethernet_listener *listener, const nethernet_status status, void *user)
{
    (void)listener;
    (void)user;
    TEST_WORKER_CHECK((NETHERNET_STATUS_OK) == (status));
    nethernet_atomic_u32_store(&listener_ready, 1);
}

static bool on_join(nethernet_listener *listener, const nethernet_join_request *request,
                    nethernet_session_events *out_events, void *user)
{
    (void)listener;
    (void)user;

    if (request->form == NETHERNET_SIGNALING_XBOX && request->player_verified &&
        request->player_claims_size < sizeof(join_claims)) {
        memcpy(join_claims, request->player_claims, request->player_claims_size);
        nethernet_atomic_u32_store(&verified_join, 1);
    }

    *out_events = (nethernet_session_events){
        .on_open = on_open,
        .on_message = on_message,
        .on_writable = NULL,
        .on_closed = on_closed,
        .user = &host,
    };

    return request->player_verified;
}

static void on_listener_closed(nethernet_listener *listener, void *user)
{
    (void)listener;
    (void)user;
    nethernet_atomic_u32_store(&listener_closed, 1);
}

static char addresses[10][160];
static nethernet_xbox_endpoints endpoints;

static void services_start(void)
{
    memset(&services, 0, sizeof(services));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &services.runtime));
    nethernet_worker *worker = nethernet_runtime_worker_at(services.runtime, 0);
    const nethernet_allocator *allocator = nethernet_runtime_allocator(services.runtime);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_signing_key_generate(&services.service_key));
    const nethernet_http_server_config server = {
        .bind_address = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}},
        .tls = NULL,
        .request_limit = 65536,
        .request_timeout_ms = 10000,
        .connection_limit = 64,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_http_server_open(worker, allocator, &server, handle, NULL, &services.http));
    services.port = nethernet_http_server_local_address(services.http).port;
    services.signaling = test_websocket_server_open(nethernet_worker_loop(worker), allocator, signaling_relay, NULL);
    services.rta = test_websocket_server_open(nethernet_worker_loop(worker), allocator, rta_answer, NULL);
    services.stun = test_stun_server_start();
    services.turn = test_turn_server_start();
    TEST_ASSERT_NOT_NULL(services.turn);
    TEST_ASSERT_NOT_NULL(services.stun);
    static const char *const paths[] = {
        "/live/connect", "/live/token", "/device", "/sisu", "/xsts", "/pf/{title}", "/discovery", "/sd",
    };

    for (size_t index = 0; index < 8; ++index) {
        snprintf(addresses[index], sizeof(addresses[index]), "http://127.0.0.1:%u%s", services.port, paths[index]);
    }

    snprintf(addresses[8], sizeof(addresses[8]), "ws://127.0.0.1:%u/connect", test_websocket_server_port(services.rta));
    endpoints = (nethernet_xbox_endpoints){
        .live_device_code = addresses[0],
        .live_token = addresses[1],
        .device_authenticate = addresses[2],
        .sisu_authorize = addresses[3],
        .xsts_authorize = addresses[4],
        .playfab = addresses[5],
        .discovery = addresses[6],
        .session_directory = addresses[7],
        .real_time_activity = addresses[8],
    };
}

static void services_stop(void)
{
    nethernet_http_server_close(services.http);
    test_websocket_server_close(services.signaling);
    test_websocket_server_close(services.rta);
    test_stun_server_stop(services.stun);
    test_turn_server_stop(services.turn);

    for (int round = 0; round < 20; ++round) {
        services_poll();
    }

    nethernet_signing_key_destroy(&services.service_key);
    nethernet_runtime_destroy(services.runtime);
}

static size_t service_key_set(char *out, const size_t capacity)
{
    char point_text[512];
    size_t size = 0;
    nethernet_ec_public_point point;
    nethernet_signing_key_public_point(&services.service_key, &point);
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, point_text, sizeof(point_text));
    nethernet_jwk_write_point(&writer, &point);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_json_writer_finish(&writer, &size));

    return (size_t)snprintf(out, capacity, "{\"keys\":[{\"kid\":\"svc\",%s]}", point_text + 1);
}

void setUp(void)
{
    test_worker_check_reset();
    memset(&host, 0, sizeof(host));
    memset(&guest, 0, sizeof(guest));
    memset(&stray, 0, sizeof(stray));
    nethernet_atomic_u32_store(&ready_accounts, 0);
    nethernet_atomic_u32_store(&accounts_closed, 0);
    nethernet_atomic_u32_store(&listener_ready, 0);
    nethernet_atomic_u32_store(&listener_closed, 0);
    nethernet_atomic_u32_store(&verified_join, 0);
    host_candidate_count = 0;
    services_start();
}

void tearDown(void)
{
    services_stop();
    TEST_ASSERT_EQUAL_UINT32(0, test_worker_check_failures());
}

/* Xbox dials started since the process began. */
static unsigned xbox_dials;

/* Signaling address of the host: the messaging ID of its published session, or its network ID. */
static const char *host_address(void)
{
    return signaling_protocol == NETHERNET_XBOX_SIGNALING_JSON_RPC ? services.host_messaging_id : "777";
}

static void dial_through_the_signaling_service(void)
{
    nethernet_runtime *runtime = NULL;
    nethernet_runtime_config runtime_config;
    nethernet_runtime_config_init(&runtime_config);
    runtime_config.worker_count = 2;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&runtime_config, &runtime));

    nethernet_xbox_account_config account_config;
    nethernet_xbox_account_config_init(&account_config);
    account_config.endpoints = &endpoints;
    account_config.refresh_token = "RT";
    account_config.request_timeout_ms = 5000;
    nethernet_xbox_account_events account_events = {
        .on_device_code = NULL,
        .on_refresh_token = NULL,
        .on_ready = account_ready,
        .on_closed = account_closed,
        .user = NULL,
    };
    nethernet_xbox_account *host_account = NULL;
    nethernet_xbox_account *guest_account = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_xbox_account_create(runtime, &account_config, &account_events, &host_account));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_xbox_account_create(runtime, &account_config, &account_events, &guest_account));

    for (uint64_t deadline = nethernet_monotonic_clock_now_ms() + 20000;
         nethernet_atomic_u32_load(&ready_accounts) < 2 && nethernet_monotonic_clock_now_ms() < deadline;) {
        services_poll();
    }

    TEST_ASSERT_EQUAL_UINT32(2, nethernet_atomic_u32_load(&ready_accounts));

    uint8_t identity_key[NETHERNET_IDENTITY_KEY_SIZE];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_identity_key_generate(identity_key));
    static char key_set[1024];
    service_key_set(key_set, sizeof(key_set));
    char issuer[64];
    snprintf(issuer, sizeof(issuer), "http://127.0.0.1:%u/", services.port);
    nethernet_listener_config config;
    nethernet_listener_config_init(&config);
    config.session_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    config.serve_endpoint = false;
    config.serve_xbox = true;
    config.xbox_account = host_account;
    config.publish_xbox_session = true;
    config.xbox_signaling = signaling_protocol;
    config.network_id = 777;
    config.identity_key = identity_key;
    config.service_keys_jwks = key_set;
    config.service_issuer = issuer;
    config.require_player_identity = true;
    config.relay_only = true;
    config.announcement = (nethernet_announcement){
        .name = "Xbox World",
        .protocol = 924,
        .version = "1.26.60",
        .level = "Level",
        .players = 1,
        .max_players = 10,
        .game_type = 0,
    };
    nethernet_listener *listener = NULL;
    nethernet_listener_events events = {
        .on_ready = on_listener_ready,
        .on_join = on_join,
        .on_closed = on_listener_closed,
        .user = NULL,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_listener_create(runtime, &config, &events, &listener));
    TEST_ASSERT_TRUE(wait_flag(&listener_ready));

    for (uint64_t deadline = nethernet_monotonic_clock_now_ms() + 10000;
         (services.handles_written == 0 || test_websocket_server_handshakes(services.signaling) == 0) &&
         nethernet_monotonic_clock_now_ms() < deadline;) {
        services_poll();
    }

    send_credentials(test_websocket_server_peer(services.signaling));

    for (uint64_t deadline = nethernet_monotonic_clock_now_ms() + 5000;
         test_stun_server_requests(services.stun) < 2 && nethernet_monotonic_clock_now_ms() < deadline;) {
        services_poll();
    }

    TEST_ASSERT_EQUAL_UINT32(2, test_stun_server_requests(services.stun));

    for (uint64_t deadline = nethernet_monotonic_clock_now_ms() + 5000;
         test_turn_server_allocations(services.turn) < 2 && nethernet_monotonic_clock_now_ms() < deadline;) {
        services_poll();
    }

    TEST_ASSERT_EQUAL_UINT32(2, test_turn_server_allocations(services.turn));

    /* The double counts a grant when it sends it; the ports take it a moment later on their workers. */
    for (uint64_t deadline = nethernet_monotonic_clock_now_ms() + 10000;
         !listener_ports_relayed(listener) && nethernet_monotonic_clock_now_ms() < deadline;) {
        services_poll();
    }

    TEST_ASSERT_TRUE(listener_ports_relayed(listener));

    for (int round = 0; round < 20; ++round) {
        services_poll();
    }

    TEST_ASSERT_EQUAL_INT(1, services.handles_written);
    TEST_ASSERT_EQUAL_INT(1, services.signed_handles);
    TEST_ASSERT_EQUAL_INT(services.sessions_written, services.signed_sessions);
    TEST_ASSERT_TRUE(services.signed_rta >= 1);
    TEST_ASSERT_TRUE(services.session_has_network_id);
    TEST_ASSERT_TRUE(services.session_has_connection);
    TEST_ASSERT_NOT_NULL(strstr(services.session_body, "\"worldName\":\"Level\""));
    TEST_ASSERT_NOT_NULL(strstr(services.session_body, "\"ownerId\":\"2535400000000001\""));

    if (signaling_protocol == NETHERNET_XBOX_SIGNALING_JSON_RPC) {
        TEST_ASSERT_NOT_NULL(strstr(services.session_body, "\"ConnectionType\":7"));
        TEST_ASSERT_EQUAL_size_t(36, strlen(services.host_messaging_id));
        TEST_ASSERT_EQUAL_INT(1, services.credential_calls);
    } else {
        TEST_ASSERT_NOT_NULL(strstr(services.session_body, "\"ConnectionType\":3"));
        TEST_ASSERT_NULL(strstr(services.session_body, "\"PmsgId\""));
    }

    nethernet_xbox_dial_config dial;
    nethernet_xbox_dial_config_init(&dial);
    dial.account = guest_account;
    dial.signaling = signaling_protocol;
    dial.server_network_id = host_address();
    dial.local_address = (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0,
                                             .ip = {127, 0, 0, 1}};
    dial.events = (nethernet_session_events){
        .on_open = on_open,
        .on_message = on_message,
        .on_writable = NULL,
        .on_closed = on_closed,
        .user = &guest,
    };

    /* Xbox dials take the workers in turn for as long as the process lives. Dials that cannot bind end on their
     * worker and leave the turn of the second worker to the next one, which so runs apart from the account. */
    nethernet_xbox_dial_config unbound = dial;
    unbound.local_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {203, 0, 113, 1}};
    unbound.events.user = &stray;

    do {
        memset(&stray, 0, sizeof(stray));
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_xbox_dial(runtime, &unbound));
        TEST_ASSERT_TRUE(wait_flag(&stray.closed));
        TEST_ASSERT_EQUAL_UINT32(0, nethernet_atomic_u32_load(&stray.opened));
    } while (++xbox_dials % 2 == 0);

    ++xbox_dials;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_xbox_dial(runtime, &dial));

    for (uint64_t deadline = nethernet_monotonic_clock_now_ms() + 10000;
         test_websocket_server_handshakes(services.signaling) < 2 && nethernet_monotonic_clock_now_ms() < deadline;) {
        services_poll();
    }

    TEST_ASSERT_EQUAL_INT(2, test_websocket_server_handshakes(services.signaling));
    send_credentials(test_websocket_server_peer(services.signaling));
    TEST_ASSERT_TRUE(wait_flag(&verified_join));
    TEST_ASSERT_NOT_NULL(strstr(join_claims, "\"xname\":\"Alex\""));
    TEST_ASSERT_TRUE(wait_flag(&guest.opened));
    TEST_ASSERT_TRUE(wait_flag(&host.messages));
    TEST_ASSERT_EQUAL_PTR(nethernet_runtime_worker_at(runtime, 1),
                          nethernet_session_worker(nethernet_atomic_pointer_load(&guest.session)));
    TEST_ASSERT_EQUAL_INT(1, services.tokens_issued);
    TEST_ASSERT_TRUE(services.relayed >= 2);

    for (uint64_t deadline = nethernet_monotonic_clock_now_ms() + 5000;
         services.guest_reflexive == 0 && nethernet_monotonic_clock_now_ms() < deadline;) {
        services_poll();
    }

    /* The relay-only host trickles its relayed candidate alone; the dialer adds its public address later. */
    TEST_ASSERT_EQUAL_INT(0, services.host_reflexive);
    TEST_ASSERT_EQUAL_INT(1, services.host_relayed);
    TEST_ASSERT_TRUE(services.guest_reflexive >= 1);
    TEST_ASSERT_TRUE(test_turn_server_relayed_out(services.turn) > 0);
    TEST_ASSERT_TRUE(test_turn_server_relayed_in(services.turn) > 0);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_CANDIDATE_RELAYED, host_candidate_type);
    TEST_ASSERT_EQUAL_size_t(1, host_candidate_count);

    if (signaling_protocol == NETHERNET_XBOX_SIGNALING_JSON_RPC) {
        /* Every signal was acknowledged to its sender, and every request of the service got its reply. */
        for (uint64_t deadline = nethernet_monotonic_clock_now_ms() + 5000;
             (services.deliveries < services.relayed || services.callback_replies < services.next_request) &&
             nethernet_monotonic_clock_now_ms() < deadline;) {
            services_poll();
        }

        TEST_ASSERT_EQUAL_INT(services.relayed, services.deliveries);
        TEST_ASSERT_EQUAL_INT((int)services.next_request, services.callback_replies);
        TEST_ASSERT_EQUAL_INT(0, services.undelivered);
    }

    int written = services.sessions_written;
    nethernet_announcement update = {
        .name = "Xbox World",
        .protocol = 924,
        .version = "1.26.60",
        .level = "Level",
        .players = 2,
        .max_players = 10,
        .game_type = 0,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_listener_set_announcement(listener, &update));

    for (uint64_t deadline = nethernet_monotonic_clock_now_ms() + 5000;
         services.sessions_written == written && nethernet_monotonic_clock_now_ms() < deadline;) {
        services_poll();
    }

    TEST_ASSERT_NOT_NULL(strstr(services.session_body, "\"MemberCount\":2"));

    nethernet_session_close(nethernet_atomic_pointer_load(&guest.session));
    TEST_ASSERT_TRUE(wait_flag(&host.closed));
    TEST_ASSERT_TRUE(wait_flag(&guest.closed));
    nethernet_session_release(nethernet_atomic_pointer_load(&host.session));
    nethernet_session_release(nethernet_atomic_pointer_load(&guest.session));
    nethernet_listener_close(listener);
    TEST_ASSERT_TRUE(wait_flag(&listener_closed));
    nethernet_xbox_account_close(host_account);
    nethernet_xbox_account_close(guest_account);

    for (uint64_t deadline = nethernet_monotonic_clock_now_ms() + 5000;
         nethernet_atomic_u32_load(&accounts_closed) < 2 && nethernet_monotonic_clock_now_ms() < deadline;) {
        services_poll();
    }

    TEST_ASSERT_EQUAL_UINT32(2, nethernet_atomic_u32_load(&accounts_closed));

    for (uint64_t settle = nethernet_monotonic_clock_now_ms() + 200; nethernet_monotonic_clock_now_ms() < settle;) {
        services_poll();
    }

    nethernet_runtime_destroy(runtime);
}

static void test_dial_through_json_rpc_signaling(void)
{
    signaling_protocol = NETHERNET_XBOX_SIGNALING_JSON_RPC;
    dial_through_the_signaling_service();
}

static void test_dial_through_websocket_signaling(void)
{
    signaling_protocol = NETHERNET_XBOX_SIGNALING_WEBSOCKET;
    dial_through_the_signaling_service();
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_dial_through_json_rpc_signaling);
    RUN_TEST(test_dial_through_websocket_signaling);

    return UNITY_END();
}
