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
 * @file decimal_text.h
 * @brief Unsigned decimal numbers in text form.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_ENCODING_DECIMAL_TEXT_H
#define NETHERNET_CORE_ENCODING_DECIMAL_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Parses a run of ASCII digits.
 *
 * @param text      Digits; no sign, spaces or prefix. Need not be null-terminated.
 * @param size      Number of characters in @p text; zero is rejected.
 * @param limit     Largest accepted value.
 * @param out_value Receives the value on success; unchanged on failure.
 * @return True when @p text holds only digits and its value does not exceed @p limit.
 */
bool nethernet_decimal_parse_u64(const char *text, size_t size, uint64_t limit, uint64_t *out_value);

/**
 * @brief Writes the digits of a value without a terminator.
 *
 * @param value    Value to write.
 * @param buffer   Destination.
 * @param capacity Size of @p buffer.
 * @return Number of digits written, or zero when they do not fit; the buffer is then untouched.
 */
size_t nethernet_decimal_format_u64(uint64_t value, char *buffer, size_t capacity);

#endif /* NETHERNET_CORE_ENCODING_DECIMAL_TEXT_H */
