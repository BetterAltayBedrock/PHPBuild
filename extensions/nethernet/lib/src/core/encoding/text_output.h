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
 * @file text_output.h
 * @brief Destination of a text that may be measured first by passing no buffer.
 */

#ifndef NETHERNET_CORE_ENCODING_TEXT_OUTPUT_H
#define NETHERNET_CORE_ENCODING_TEXT_OUTPUT_H

#include <stddef.h>

/** @brief Destination buffer of a writer and where it reports the length. */
typedef struct nethernet_text_output {
    char *buffer;    /**< Destination; null to measure. */
    size_t capacity; /**< Destination size; a terminator is written when it fits. */
    size_t *size;    /**< Receives the length without terminator, also when the destination is too small. */
} nethernet_text_output;

#endif /* NETHERNET_CORE_ENCODING_TEXT_OUTPUT_H */
