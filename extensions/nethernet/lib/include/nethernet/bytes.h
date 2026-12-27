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
 * @file bytes.h
 * @brief Byte and text views shared by the transport and the protocol API.
 */

#ifndef NETHERNET_BYTES_H
#define NETHERNET_BYTES_H

#include <stddef.h>

/** @brief Bytes that the view does not own. */
typedef struct nethernet_bytes {
    const void *data; /**< Bytes; may be null when @c size is zero. */
    size_t size;      /**< Number of bytes. */
} nethernet_bytes;

/**
 * @brief Characters that the view does not own and that are not terminated.
 *
 * The protocol carries text as UTF-8 without validating it; a view holds exactly the bytes that arrived or that
 * will be sent.
 */
typedef struct nethernet_text {
    const char *data; /**< First character; may be null when @c size is zero. */
    size_t size;      /**< Number of bytes. */
} nethernet_text;

/** @brief Builds a text view of a string literal without measuring it at run time. */
#define NETHERNET_TEXT(literal) ((nethernet_text){.data = (literal), .size = sizeof(literal) - 1U})

#endif /* NETHERNET_BYTES_H */
