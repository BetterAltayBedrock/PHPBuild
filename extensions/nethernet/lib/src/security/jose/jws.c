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
 * @file jws.c
 * @brief JSON Web Signatures in compact form.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/jose/jws.h"

#include <string.h>

#include "core/encoding/base64.h"
#include "core/encoding/bounded_text.h"
#include "core/encoding/text_builder.h"
#include "core/json/json_reader.h"
#include "core/memory/allocation.h"
#include "security/jose/jose_names.h"

enum { signature_limit = 512, header_tokens = 32 };

nethernet_status nethernet_jws_split(const char *text, const size_t size, nethernet_jws_parts *out)
{
    const char *first = text != NULL ? memchr(text, '.', size) : NULL;

    if (first == NULL) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const size_t after_first = (size_t)(first - text) + 1;
    const char *second = memchr(first + 1, '.', size - after_first);

    if (second == NULL || memchr(second + 1, '.', size - (size_t)(second - text) - 1) != NULL) {
        return NETHERNET_STATUS_MALFORMED;
    }

    *out = (nethernet_jws_parts){
        .header = text,
        .header_size = (size_t)(first - text),
        .payload = first + 1,
        .payload_size = (size_t)(second - first - 1),
        .signature = second + 1,
        .signature_size = size - (size_t)(second - text) - 1,
    };

    return out->header_size > 0 && out->signature_size > 0 ? NETHERNET_STATUS_OK : NETHERNET_STATUS_MALFORMED;
}

nethernet_status nethernet_jws_read_header(const nethernet_jws_parts *parts, nethernet_jws_header *out)
{
    static const char *const names[] = {NETHERNET_JOSE_VALUE_ES256, NETHERNET_JOSE_VALUE_ES384,
                                        NETHERNET_JOSE_VALUE_RS256};
    char json[NETHERNET_JWS_HEADER_LIMIT];
    size_t size = 0;
    nethernet_json_token tokens[header_tokens];
    nethernet_json_document document;
    char algorithm[16];
    size_t algorithm_size = 0;

    if (!nethernet_base64_decode(parts->header, parts->header_size, NETHERNET_BASE64_URL, (uint8_t *)json, sizeof(json),
                                 &size) ||
        nethernet_json_parse(json, size, tokens, header_tokens, &document) != NETHERNET_STATUS_OK ||
        !nethernet_json_string(&document, nethernet_json_member(&document, 0, NETHERNET_JOSE_KEY_ALG), algorithm,
                               sizeof(algorithm), &algorithm_size)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    out->key_id[0] = '\0';
    const size_t key_id = nethernet_json_member(&document, 0, NETHERNET_JOSE_KEY_KID);

    if (key_id != SIZE_MAX && !nethernet_json_string(&document, key_id, out->key_id, sizeof(out->key_id), &size)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    for (size_t index = 0; index < sizeof(names) / sizeof(names[0]); ++index) {
        if (strcmp(algorithm, names[index]) == 0) {
            out->algorithm = (nethernet_signature_algorithm)index;

            return NETHERNET_STATUS_OK;
        }
    }

    return NETHERNET_STATUS_INVALID_ARGUMENT;
}

bool nethernet_jws_verify(const nethernet_allocator *allocator, const nethernet_jws_parts *parts,
                          const char *encoded_payload, const size_t payload_size, const nethernet_verification_key *key)
{
    nethernet_jws_header header;
    uint8_t signature[signature_limit];
    size_t signature_size = 0;

    if (nethernet_jws_read_header(parts, &header) != NETHERNET_STATUS_OK || header.algorithm != key->algorithm ||
        !nethernet_base64_decode(parts->signature, parts->signature_size, NETHERNET_BASE64_URL, signature,
                                 sizeof(signature), &signature_size)) {
        return false;
    }

    const size_t input_size = parts->header_size + 1 + payload_size;
    char *input = nethernet_allocate(allocator, input_size, 1);

    if (input == NULL) {
        return false;
    }

    memcpy(input, parts->header, parts->header_size);
    input[parts->header_size] = '.';

    if (payload_size > 0) {
        memcpy(input + parts->header_size + 1, encoded_payload, payload_size);
    }

    const bool valid = nethernet_verification_key_verify(key, input, input_size, signature, signature_size);
    nethernet_release(allocator, input, input_size);

    return valid;
}

bool nethernet_jws_decode_payload(const nethernet_jws_parts *parts, char *buffer, const size_t capacity,
                                  size_t *out_size)
{
    if (capacity == 0 ||
        !nethernet_base64_decode(parts->payload, parts->payload_size, NETHERNET_BASE64_URL, (uint8_t *)buffer,
                                 capacity - 1, out_size)) {
        return false;
    }

    buffer[*out_size] = '\0';

    return true;
}

nethernet_status nethernet_jws_sign(const nethernet_allocator *allocator, const nethernet_signing_key *key,
                                    const char *header_json, const void *payload, const size_t payload_size,
                                    const bool detached, const nethernet_text_output output)
{
    char *buffer = output.buffer;
    const size_t capacity = output.capacity;
    size_t *out_size = output.size;

    const size_t header_size = nethernet_bounded_length(header_json, NETHERNET_TEXT_LIMIT);
    const size_t header_encoded = nethernet_base64_encoded_size(header_size, NETHERNET_BASE64_URL);
    const size_t payload_encoded = nethernet_base64_encoded_size(payload_size, NETHERNET_BASE64_URL);
    const size_t input_size = header_encoded + 1 + payload_encoded;
    char *input = nethernet_allocate(allocator, input_size, 1);

    if (input == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    nethernet_base64_encode(header_json, header_size, NETHERNET_BASE64_URL, input, header_encoded);
    input[header_encoded] = '.';
    nethernet_base64_encode(payload, payload_size, NETHERNET_BASE64_URL, input + header_encoded + 1, payload_encoded);
    uint8_t signature[NETHERNET_SIGNING_KEY_SIGNATURE_SIZE];
    const nethernet_status status = nethernet_signing_key_sign(key, input, input_size, signature);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_release(allocator, input, input_size);

        return status;
    }

    char encoded_signature[128];
    const size_t signature_size = nethernet_base64_encode(signature, sizeof(signature), NETHERNET_BASE64_URL,
                                                          encoded_signature, sizeof(encoded_signature));
    nethernet_text_builder builder;
    nethernet_text_builder_init(&builder, buffer, capacity);
    nethernet_text_builder_append(&builder, input, detached ? header_encoded + 1 : input_size);
    nethernet_text_builder_append(&builder, ".", 1);
    nethernet_text_builder_append(&builder, encoded_signature, signature_size);
    nethernet_release(allocator, input, input_size);
    *out_size = builder.size;

    return nethernet_text_builder_finish(&builder) ? NETHERNET_STATUS_OK : NETHERNET_STATUS_BUFFER_TOO_SMALL;
}
