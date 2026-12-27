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
 * @file text_copy.h
 * @brief Owned copies of terminated strings, bounded so that an unterminated or oversized input is refused instead of
 * cut.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
