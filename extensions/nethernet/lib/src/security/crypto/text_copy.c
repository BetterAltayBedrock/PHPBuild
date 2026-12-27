/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file text_copy.c
 * @brief String copies measured once with a bound; the release measures the copy, which is always terminated.
 */

#include "security/crypto/text_copy.h"

#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/memory/allocation.h"
#include "security/crypto/secure_zero.h"

nethernet_status nethernet_text_duplicate(const nethernet_allocator *allocator, const char *text, const size_t limit,
                                          char **out_copy)
{
    *out_copy = NULL;

    if (text == NULL) {
        return NETHERNET_STATUS_OK;
    }

    const size_t bound = limit < NETHERNET_PEM_TEXT_LIMIT ? limit : NETHERNET_PEM_TEXT_LIMIT;
    const size_t size = nethernet_bounded_length(text, bound + 1);

    if (size > bound) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    char *copy = nethernet_allocate(allocator, size + 1, 1);

    if (copy == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    memcpy(copy, text, size);
    copy[size] = '\0';
    *out_copy = copy;

    return NETHERNET_STATUS_OK;
}

void nethernet_text_release(const nethernet_allocator *allocator, char *copy)
{
    if (copy == NULL) {
        return;
    }

    const size_t size = nethernet_bounded_length(copy, NETHERNET_PEM_TEXT_LIMIT) + 1;
    nethernet_secure_zero(copy, size);
    nethernet_release(allocator, copy, size);
}
