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
 * @file jwk_set.c
 * @brief Set of public keys identified by "kid".
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/jose/jwk_set.h"

#include <string.h>

#include "security/jose/jose_names.h"
#include "security/jose/jwk.h"

enum { set_token_limit = 512 };

void nethernet_jwk_set_clear(nethernet_jwk_set *set)
{
    for (size_t index = 0; index < set->count; ++index) {
        nethernet_verification_key_destroy(&set->entries[index].key);
    }

    set->count = 0;
}

nethernet_status nethernet_jwk_set_load(nethernet_jwk_set *set, const char *text, const size_t size)
{
    nethernet_json_token tokens[set_token_limit];
    nethernet_json_document document;
    nethernet_jwk_set_clear(set);
    const nethernet_status status = nethernet_json_parse(text, size, tokens, set_token_limit, &document);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    const size_t keys = nethernet_json_member(&document, 0, NETHERNET_JOSE_KEY_KEYS);

    for (size_t position = 0; set->count < NETHERNET_JWK_SET_LIMIT; ++position) {
        const size_t element = nethernet_json_element(&document, keys, position);

        if (element == SIZE_MAX) {
            break;
        }

        nethernet_jwk_set_entry *entry = &set->entries[set->count];
        size_t key_id_size = 0;
        entry->key_id[0] = '\0';
        const size_t key_id = nethernet_json_member(&document, element, NETHERNET_JOSE_KEY_KID);

        if (key_id != SIZE_MAX &&
            !nethernet_json_string(&document, key_id, entry->key_id, sizeof(entry->key_id), &key_id_size)) {
            continue;
        }

        if (nethernet_jwk_import(&document, element, &entry->key) == NETHERNET_STATUS_OK) {
            ++set->count;
        }
    }

    return set->count > 0 ? NETHERNET_STATUS_OK : NETHERNET_STATUS_MALFORMED;
}

const nethernet_verification_key *nethernet_jwk_set_find_named(const nethernet_jwk_set *set,
                                                               const nethernet_jws_header *header)
{
    for (size_t index = 0; index < set->count && header->key_id[0] != '\0'; ++index) {
        const nethernet_jwk_set_entry *entry = &set->entries[index];

        if (entry->key.algorithm == header->algorithm && strcmp(entry->key_id, header->key_id) == 0) {
            return &entry->key;
        }
    }

    return NULL;
}

const nethernet_verification_key *nethernet_jwk_set_find(const nethernet_jwk_set *set,
                                                         const nethernet_jws_header *header)
{
    const nethernet_verification_key *fallback = NULL;

    for (size_t index = 0; index < set->count; ++index) {
        const nethernet_jwk_set_entry *entry = &set->entries[index];

        if (entry->key.algorithm != header->algorithm) {
            continue;
        }

        if (strcmp(entry->key_id, header->key_id) == 0) {
            return &entry->key;
        }

        /* Keys without an identifier, or a token without one, match when no exact identifier does. */
        if (fallback == NULL && (entry->key_id[0] == '\0' || header->key_id[0] == '\0')) {
            fallback = &entry->key;
        }
    }

    return fallback;
}
