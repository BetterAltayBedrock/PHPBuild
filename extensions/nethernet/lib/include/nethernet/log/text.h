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
 * @file text.h
 * @brief Text views passed to and from the library.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_LOG_TEXT_H
#define NETHERNET_LOG_TEXT_H

#include <stddef.h>

#include "nethernet/log/linkage.h"

NETHERNET_LOG_EXTERN_C_BEGIN

/**
 * @brief Characters with their length; not terminated.
 *
 * Text is expected to be UTF-8. Bytes that are not valid UTF-8 are kept and written escaped, so a record never
 * produces output that a reader of the log could take for something else.
 */
typedef struct nethernet_log_text {
    const char *data; /**< First character; may be null when @c size is zero. */
    size_t size;      /**< Number of bytes, or NETHERNET_LOG_TEXT_TERMINATED. */
} nethernet_log_text;

/**
 * @brief Size of a text that ends at its first NUL character.
 *
 * The library measures it, up to the text limit of the logger; a longer text is cut at that limit and marked as
 * cut in the output.
 */
#define NETHERNET_LOG_TEXT_TERMINATED ((size_t)-1)

/** @brief View of a string literal; anything else does not compile. */
#define NETHERNET_LOG_TEXT_LITERAL(literal) ((nethernet_log_text){.data = "" literal, .size = sizeof("" literal) - 1U})

/** @brief View of a NUL-terminated string, measured by the library. */
#define NETHERNET_LOG_TEXT_STRING(string)                                                                              \
    ((nethernet_log_text){.data = (string), .size = NETHERNET_LOG_TEXT_TERMINATED})

NETHERNET_LOG_EXTERN_C_END

#endif /* NETHERNET_LOG_TEXT_H */
