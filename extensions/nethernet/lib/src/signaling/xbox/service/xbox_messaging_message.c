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
 * @file xbox_messaging_message.c
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

/**
 * @brief JSON-RPC messages of the Minecraft player messaging service: calls, replies and signals inside envelopes.
 */

#include "signaling/xbox/service/xbox_messaging_message.h"

#include <string.h>

#include "core/json/json_writer.h"

#define MESSAGING_KEY_JSONRPC      "jsonrpc"
#define MESSAGING_KEY_ID           "id"
#define MESSAGING_KEY_METHOD       "method"
#define MESSAGING_KEY_PARAMS       "params"
#define MESSAGING_KEY_RESULT       "result"
#define MESSAGING_KEY_ERROR        "error"
#define MESSAGING_KEY_CODE         "code"
#define MESSAGING_KEY_MESSAGE      "message"
#define MESSAGING_KEY_TO_PLAYER_ID "toPlayerId"
#define MESSAGING_KEY_MESSAGE_ID   "messageId"
#define MESSAGING_KEY_NETWORK_ID   "netherNetId"

#define MESSAGING_KEY_ENVELOPE_FROM    "From"
#define MESSAGING_KEY_ENVELOPE_MESSAGE "Message"
#define MESSAGING_KEY_ENVELOPE_ID      "Id"
#define MESSAGING_KEY_FAILURE_CODE     "Code"

#define MESSAGING_VALUE_VERSION "2.0"

#define MESSAGING_METHOD_SEND     "Signaling_SendClientMessage_v1_0"
#define MESSAGING_METHOD_RECEIVE  "Signaling_ReceiveMessage_v1_0"
#define MESSAGING_METHOD_PONG     "System_Pong_v1_0"
#define MESSAGING_METHOD_SIGNAL   "Signaling_WebRtc_v1_0"
#define MESSAGING_METHOD_DELIVERY "Signaling_DeliveryNotification_V1_0"

/* JSON-RPC error of a method the receiver does not serve. */
#define MESSAGING_CODE_METHOD_NOT_FOUND (-32601)
#define MESSAGING_TEXT_METHOD_NOT_FOUND "Method not found"

#define MESSAGING_METHOD_LIMIT 64U

static void messaging_begin(nethernet_json_writer *writer, char *out, const size_t capacity)
{
    nethernet_json_writer_init(writer, out, capacity);
    nethernet_json_writer_begin_object(writer);
    nethernet_json_writer_key(writer, MESSAGING_KEY_JSONRPC);
    nethernet_json_writer_string(writer, MESSAGING_VALUE_VERSION);
}

static size_t messaging_finish(nethernet_json_writer *writer)
{
    size_t size = 0;
    nethernet_json_writer_end_object(writer);

    return nethernet_json_writer_finish(writer, &size) == NETHERNET_STATUS_OK ? size : 0;
}

static void messaging_begin_call(nethernet_json_writer *writer, const int64_t id, const char *method)
{
    nethernet_json_writer_key(writer, MESSAGING_KEY_ID);
    nethernet_json_writer_integer(writer, id);
    nethernet_json_writer_key(writer, MESSAGING_KEY_METHOD);
    nethernet_json_writer_string(writer, method);
    nethernet_json_writer_key(writer, MESSAGING_KEY_PARAMS);
    nethernet_json_writer_begin_object(writer);
}

size_t nethernet_messaging_call_write(const int64_t id, const char *method, char *out, const size_t capacity)
{
    nethernet_json_writer writer;
    messaging_begin(&writer, out, capacity);
    messaging_begin_call(&writer, id, method);
    nethernet_json_writer_end_object(&writer);

    return messaging_finish(&writer);
}

size_t nethernet_messaging_send_write(const int64_t id, const char *to, const char *message_id, const char *inner,
                                      const size_t inner_size, char *out, const size_t capacity)
{
    nethernet_json_writer writer;
    messaging_begin(&writer, out, capacity);
    messaging_begin_call(&writer, id, MESSAGING_METHOD_SEND);
    nethernet_json_writer_key(&writer, MESSAGING_KEY_TO_PLAYER_ID);
    nethernet_json_writer_string(&writer, to);
    nethernet_json_writer_key(&writer, MESSAGING_KEY_MESSAGE_ID);
    nethernet_json_writer_string(&writer, message_id);
    nethernet_json_writer_key(&writer, MESSAGING_KEY_MESSAGE);
    nethernet_json_writer_string_bytes(&writer, inner, inner_size);
    nethernet_json_writer_end_object(&writer);

    return messaging_finish(&writer);
}

static size_t messaging_finish_inner(nethernet_json_writer *writer, const char *method)
{
    nethernet_json_writer_end_object(writer);
    nethernet_json_writer_key(writer, MESSAGING_KEY_JSONRPC);
    nethernet_json_writer_string(writer, MESSAGING_VALUE_VERSION);
    nethernet_json_writer_key(writer, MESSAGING_KEY_METHOD);
    nethernet_json_writer_string(writer, method);

    return messaging_finish(writer);
}

size_t nethernet_messaging_signal_write(const char *network_id, const char *signal, const size_t signal_size, char *out,
                                        const size_t capacity)
{
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, out, capacity);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, MESSAGING_KEY_PARAMS);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, MESSAGING_KEY_NETWORK_ID);
    nethernet_json_writer_string(&writer, network_id);
    nethernet_json_writer_key(&writer, MESSAGING_KEY_MESSAGE);
    nethernet_json_writer_string_bytes(&writer, signal, signal_size);

    return messaging_finish_inner(&writer, MESSAGING_METHOD_SIGNAL);
}

size_t nethernet_messaging_delivery_write(const char *message_id, char *out, const size_t capacity)
{
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, out, capacity);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, MESSAGING_KEY_PARAMS);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, MESSAGING_KEY_MESSAGE_ID);
    nethernet_json_writer_string(&writer, message_id);

    return messaging_finish_inner(&writer, MESSAGING_METHOD_DELIVERY);
}

size_t nethernet_messaging_reply_write(const nethernet_messaging_request_id *id, const bool served, char *out,
                                       const size_t capacity)
{
    nethernet_json_writer writer;
    messaging_begin(&writer, out, capacity);
    nethernet_json_writer_key(&writer, MESSAGING_KEY_ID);

    if (id->textual) {
        nethernet_json_writer_string(&writer, id->text);
    } else {
        nethernet_json_writer_integer(&writer, id->number);
    }

    if (served) {
        nethernet_json_writer_key(&writer, MESSAGING_KEY_RESULT);
        nethernet_json_writer_null(&writer);
    } else {
        nethernet_json_writer_key(&writer, MESSAGING_KEY_ERROR);
        nethernet_json_writer_begin_object(&writer);
        nethernet_json_writer_key(&writer, MESSAGING_KEY_CODE);
        nethernet_json_writer_integer(&writer, MESSAGING_CODE_METHOD_NOT_FOUND);
        nethernet_json_writer_key(&writer, MESSAGING_KEY_MESSAGE);
        nethernet_json_writer_string(&writer, MESSAGING_TEXT_METHOD_NOT_FOUND);
        nethernet_json_writer_end_object(&writer);
    }

    return messaging_finish(&writer);
}

/* Reads a text member; an absent member leaves the destination empty, an unreadable one fails. */
static bool messaging_text(const nethernet_json_document *document, const size_t object, const char *key, char *out,
                           const size_t capacity)
{
    const size_t value = nethernet_json_member(document, object, key);
    size_t size = 0;
    out[0] = '\0';

    return value == SIZE_MAX || nethernet_json_string(document, value, out, capacity, &size);
}

/* Reads an identifier that the sender may write as a text or as a number. */
static bool messaging_identifier(const nethernet_json_document *document, const size_t value, char *out,
                                 const size_t capacity)
{
    size_t size = 0;
    out[0] = '\0';

    if (nethernet_json_type_of(document, value) != NETHERNET_JSON_NUMBER) {
        return value == SIZE_MAX || nethernet_json_string(document, value, out, capacity, &size);
    }

    const nethernet_json_token *token = &document->tokens[value];

    if (token->length >= capacity) {
        return false;
    }

    memcpy(out, document->text + token->start, token->length);
    out[token->length] = '\0';

    return true;
}

static bool messaging_request_id(const nethernet_json_document *document, nethernet_messaging_request_id *out)
{
    const size_t value = nethernet_json_member(document, 0, MESSAGING_KEY_ID);
    size_t size = 0;

    switch (nethernet_json_type_of(document, value)) {
    case NETHERNET_JSON_NUMBER:
        out->present = true;

        return nethernet_json_integer(document, value, &out->number);
    case NETHERNET_JSON_STRING:
        out->present = true;
        out->textual = true;

        return nethernet_json_string(document, value, out->text, sizeof(out->text), &size);
    default:
        return true;
    }
}

nethernet_status nethernet_messaging_frame_read(const char *json, const size_t size, nethernet_messaging_frame *out)
{
    char method[MESSAGING_METHOD_LIMIT + 1];
    size_t method_size = 0;
    out->kind = NETHERNET_MESSAGING_FRAME_UNKNOWN;
    out->id = (nethernet_messaging_request_id){.present = false, .textual = false, .number = 0, .text = {0}};
    out->result = SIZE_MAX;
    out->error_code = 0;
    out->envelopes = SIZE_MAX;

    if (nethernet_json_parse(json, size, out->tokens, NETHERNET_MESSAGING_TOKEN_LIMIT, &out->document) !=
        NETHERNET_STATUS_OK || nethernet_json_type_of(&out->document, 0) != NETHERNET_JSON_OBJECT ||
        !messaging_request_id(&out->document, &out->id)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const nethernet_json_document *document = &out->document;
    const size_t name = nethernet_json_member(document, 0, MESSAGING_KEY_METHOD);

    if (name == SIZE_MAX) {
        const size_t error = nethernet_json_member(document, 0, MESSAGING_KEY_ERROR);
        out->result = nethernet_json_member(document, 0, MESSAGING_KEY_RESULT);

        if (!out->id.present || out->id.textual || (error == SIZE_MAX && out->result == SIZE_MAX)) {
            return NETHERNET_STATUS_MALFORMED;
        }

        out->kind = nethernet_json_type_of(document, error) == NETHERNET_JSON_OBJECT ? NETHERNET_MESSAGING_FRAME_ERROR
                                                                                     : NETHERNET_MESSAGING_FRAME_RESULT;
        (void)nethernet_json_integer(document, nethernet_json_member(document, error, MESSAGING_KEY_CODE),
                                     &out->error_code);

        return NETHERNET_STATUS_OK;
    }

    if (!nethernet_json_string(document, name, method, sizeof(method), &method_size)) {
        return nethernet_json_type_of(document, name) == NETHERNET_JSON_STRING ? NETHERNET_STATUS_OK
                                                                               : NETHERNET_STATUS_MALFORMED;
    }

    if (strcmp(method, MESSAGING_METHOD_RECEIVE) == 0) {
        out->kind = NETHERNET_MESSAGING_FRAME_RECEIVE;
        out->envelopes = nethernet_json_member(document, 0, MESSAGING_KEY_PARAMS);
    } else if (strcmp(method, MESSAGING_METHOD_PONG) == 0) {
        out->kind = NETHERNET_MESSAGING_FRAME_PONG;
    }

    return NETHERNET_STATUS_OK;
}

size_t nethernet_messaging_envelope_count(const nethernet_messaging_frame *frame)
{
    if (frame->kind != NETHERNET_MESSAGING_FRAME_RECEIVE) {
        return 0;
    }

    switch (nethernet_json_type_of(&frame->document, frame->envelopes)) {
    case NETHERNET_JSON_ARRAY:
        return frame->document.tokens[frame->envelopes].children;
    case NETHERNET_JSON_OBJECT:
        return 1;
    default:
        return 0;
    }
}

/* Reads the inner message of an envelope; @p text holds it and the space after it receives the signal. */
static nethernet_status messaging_inner_read(char *text, const size_t size, const size_t capacity,
                                             nethernet_messaging_envelope *out)
{
    nethernet_json_token tokens[NETHERNET_MESSAGING_TOKEN_LIMIT];
    nethernet_json_document document;
    char method[MESSAGING_METHOD_LIMIT + 1];
    size_t method_size = 0;

    if (nethernet_json_parse(text, size, tokens, NETHERNET_MESSAGING_TOKEN_LIMIT, &document) != NETHERNET_STATUS_OK ||
        nethernet_json_type_of(&document, 0) != NETHERNET_JSON_OBJECT) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const size_t name = nethernet_json_member(&document, 0, MESSAGING_KEY_METHOD);
    const size_t params = nethernet_json_member(&document, 0, MESSAGING_KEY_PARAMS);

    if (name == SIZE_MAX) {
        out->kind = NETHERNET_MESSAGING_INNER_ERROR;

        return nethernet_json_integer(&document, nethernet_json_member(&document, 0, MESSAGING_KEY_FAILURE_CODE),
                                      &out->error_code)
                   ? NETHERNET_STATUS_OK
                   : NETHERNET_STATUS_MALFORMED;
    }

    if (!nethernet_json_string(&document, name, method, sizeof(method), &method_size)) {
        return nethernet_json_type_of(&document, name) == NETHERNET_JSON_STRING ? NETHERNET_STATUS_OK
                                                                                : NETHERNET_STATUS_MALFORMED;
    }

    if (strcmp(method, MESSAGING_METHOD_DELIVERY) == 0) {
        out->kind = NETHERNET_MESSAGING_INNER_DELIVERED;

        return messaging_text(&document, params, MESSAGING_KEY_MESSAGE_ID, out->delivered, sizeof(out->delivered)) &&
                       out->delivered[0] != '\0'
                   ? NETHERNET_STATUS_OK
                   : NETHERNET_STATUS_MALFORMED;
    }

    if (strcmp(method, MESSAGING_METHOD_SIGNAL) != 0) {
        return NETHERNET_STATUS_OK;
    }

    char *signal = text + size + 1;
    out->kind = NETHERNET_MESSAGING_INNER_SIGNAL;
    out->signal = signal;

    return messaging_identifier(&document, nethernet_json_member(&document, params, MESSAGING_KEY_NETWORK_ID),
                                out->network_id, sizeof(out->network_id)) &&
           nethernet_json_string(&document, nethernet_json_member(&document, params, MESSAGING_KEY_MESSAGE), signal,
                                 capacity - size - 1, &out->signal_size) ? NETHERNET_STATUS_OK
                                                                         : NETHERNET_STATUS_MALFORMED;
}

nethernet_status nethernet_messaging_envelope_read(const nethernet_messaging_frame *frame, const size_t position,
                                                   char *buffer, const size_t capacity,
                                                   nethernet_messaging_envelope *out)
{
    const nethernet_json_document *document = &frame->document;
    const size_t envelope = nethernet_json_type_of(document, frame->envelopes) == NETHERNET_JSON_ARRAY
                                ? nethernet_json_element(document, frame->envelopes, position)
                                : frame->envelopes;
    size_t size = 0;
    memset(out, 0, sizeof(*out));
    out->kind = NETHERNET_MESSAGING_INNER_UNKNOWN;
    out->signal = "";

    if (position >= nethernet_messaging_envelope_count(frame) ||
        nethernet_json_type_of(document, envelope) != NETHERNET_JSON_OBJECT ||
        !messaging_text(document, envelope, MESSAGING_KEY_ENVELOPE_FROM, out->from, sizeof(out->from)) ||
        !messaging_text(document, envelope, MESSAGING_KEY_ENVELOPE_ID, out->id, sizeof(out->id)) ||
        !nethernet_json_string(document, nethernet_json_member(document, envelope, MESSAGING_KEY_ENVELOPE_MESSAGE),
                               buffer, capacity, &size) || size + 1 >= capacity) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return messaging_inner_read(buffer, size, capacity, out);
}
