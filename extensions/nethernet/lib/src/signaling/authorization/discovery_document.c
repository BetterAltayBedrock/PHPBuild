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
 * @file discovery_document.c
 * @brief Reader of the discovery document that lists the Minecraft services and their settings.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/authorization/discovery_document.h"

#include "core/json/json_reader.h"
#include "core/memory/allocation.h"

#define DOCUMENT_KEY_RESULT               "result"
#define DOCUMENT_KEY_SERVICE_ENVIRONMENTS "serviceEnvironments"
#define DOCUMENT_KEY_PROD                 "prod"

nethernet_status nethernet_discovery_document_setting(const nethernet_allocator *allocator, const char *text,
                                                      const size_t size, const char *service, const char *setting,
                                                      char *buffer, const size_t capacity)
{
    const size_t token_count = (size / 2) + 16;
    nethernet_json_token *tokens =
        nethernet_allocate(allocator, token_count * sizeof(nethernet_json_token), _Alignof(nethernet_json_token));

    if (tokens == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    nethernet_json_document document;
    nethernet_status status = nethernet_json_parse(text, size, tokens, token_count, &document);

    if (status == NETHERNET_STATUS_OK) {
        size_t node = nethernet_json_member(&document, 0, DOCUMENT_KEY_RESULT);
        node = nethernet_json_member(&document, node, DOCUMENT_KEY_SERVICE_ENVIRONMENTS);
        node = nethernet_json_member(&document, node, service);
        node = nethernet_json_member(&document, node, DOCUMENT_KEY_PROD);
        node = nethernet_json_member(&document, node, setting);
        size_t value_size = 0;

        if (nethernet_json_type_of(&document, node) != NETHERNET_JSON_STRING) {
            status = NETHERNET_STATUS_MALFORMED;
        } else if (!nethernet_json_string(&document, node, buffer, capacity, &value_size)) {
            status = NETHERNET_STATUS_BUFFER_TOO_SMALL;
        }
    } else {
        status = NETHERNET_STATUS_MALFORMED;
    }

    nethernet_release(allocator, tokens, token_count * sizeof(nethernet_json_token));

    return status;
}
