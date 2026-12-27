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
 * @file text_copy.h
 * @brief Owned copies of terminated strings, bounded so that an unterminated or oversized input is refused instead of
 * cut.
 */

#ifndef NETHERNET_SECURITY_CRYPTO_TEXT_COPY_H
#define NETHERNET_SECURITY_CRYPTO_TEXT_COPY_H

#include <stddef.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"

/**
 * @brief Copies a string.
 *
 * @param allocator Provider.
 * @param text      String to copy, or null.
 * @param limit     Longest length accepted, at most NETHERNET_PEM_TEXT_LIMIT.
 * @param out_copy  Receives the copy, or null when @p text is null or on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT when the string is longer than @p limit, or
 *         NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_text_duplicate(const nethernet_allocator *allocator, const char *text, size_t limit,
                                          char **out_copy);

/**
 * @brief Erases and frees a copy made by nethernet_text_duplicate().
 *
 * @param allocator Provider given to nethernet_text_duplicate().
 * @param copy      Copy; null is ignored.
 */
void nethernet_text_release(const nethernet_allocator *allocator, char *copy);

#endif /* NETHERNET_SECURITY_CRYPTO_TEXT_COPY_H */
