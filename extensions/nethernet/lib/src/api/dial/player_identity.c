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
 * @file player_identity.c
 * @brief Player identity placed in offers: the service token when one is given, a self-signed token otherwise.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "api/dial/player_identity.h"

#include <time.h>

#include "core/memory/allocation.h"
#include "security/crypto/signing_key.h"
#include "security/identity/identity_assertion.h"

static nethernet_status player_identity_write(const nethernet_allocator *allocator, const char *token,
                                              const nethernet_signing_key *key, const char *domain,
                                              const uint8_t fingerprint[NETHERNET_SHA256_SIZE],
                                              const nethernet_text_output output)
{
    if (token != NULL) {
        return nethernet_identity_create_player(allocator, token, key, fingerprint, domain, output);
    }

    return nethernet_identity_create_offline_player(allocator, key, fingerprint, time(NULL), output);
}

nethernet_status nethernet_player_identity_build(const nethernet_allocator *allocator, const char *token,
                                                 const uint8_t *key, const char *domain,
                                                 const uint8_t fingerprint[NETHERNET_SHA256_SIZE], char **out_text,
                                                 size_t *out_size)
{
    *out_text = NULL;

    if ((token != NULL && (key == NULL || domain == NULL)) || fingerprint == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_signing_key signing;
    nethernet_status status = key != NULL ? nethernet_signing_key_import(&signing, key)
                                          : nethernet_signing_key_generate(&signing);
    size_t size = 0;

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    char *text = NULL;
    status = player_identity_write(allocator, token, &signing, domain, fingerprint,
                                   (nethernet_text_output){.buffer = NULL, .capacity = 0, .size = &size});

    if (status == NETHERNET_STATUS_BUFFER_TOO_SMALL) {
        text = nethernet_allocate(allocator, size + 1, 1);
        status = text == NULL ? NETHERNET_STATUS_OUT_OF_MEMORY
                              : player_identity_write(allocator, token, &signing, domain, fingerprint,
                                                      (nethernet_text_output){.buffer = text, .capacity = size + 1,
                                                                              .size = &size});
    }

    nethernet_signing_key_destroy(&signing);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_player_identity_release(allocator, text, size);

        return status;
    }

    *out_text = text;
    *out_size = size;

    return NETHERNET_STATUS_OK;
}

void nethernet_player_identity_release(const nethernet_allocator *allocator, char *text, const size_t size)
{
    if (text != NULL) {
        nethernet_release(allocator, text, size + 1);
    }
}
