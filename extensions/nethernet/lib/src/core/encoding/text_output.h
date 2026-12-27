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
 * @file text_output.h
 * @brief Destination of a text that may be measured first by passing no buffer.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
