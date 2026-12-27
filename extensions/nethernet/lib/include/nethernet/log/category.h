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
 * @file category.h
 * @brief Records and the channels they are written to.
 */

#ifndef NETHERNET_LOG_CATEGORY_H
#define NETHERNET_LOG_CATEGORY_H

#include <stdbool.h>
#include <stddef.h>

#include "nethernet/log/field.h"
#include "nethernet/log/level.h"
#include "nethernet/log/linkage.h"
#include "nethernet/log/status.h"
#include "nethernet/log/text.h"

NETHERNET_LOG_EXTERN_C_BEGIN

/** @brief A named channel of a logger, such as "net.session". It lives as long as its logger. */
typedef struct nethernet_log_category nethernet_log_category;
typedef struct nethernet_log_logger nethernet_log_logger;

/** @brief One record. */
typedef struct nethernet_log_entry {
    nethernet_log_level level;         /**< Severity. */
    nethernet_log_text message;        /**< Message. */
    const nethernet_log_field *fields; /**< Fields; may be null when @c field_count is zero. */
    size_t field_count;                /**< Number of fields. */
} nethernet_log_entry;

/** @brief Returns the category of a name, making it on first use, or NETHERNET_LOG_STATUS_LIMIT_REACHED. */
NETHERNET_LOG_NODISCARD nethernet_log_status nethernet_log_logger_category(nethernet_log_logger *logger,
                                                                           nethernet_log_text name,
                                                                           nethernet_log_category **out_category);

/** @brief Tells whether a record of a level would be written. A null category writes nothing. */
bool nethernet_log_enabled(const nethernet_log_category *category, nethernet_log_level level);

/** @brief Writes a record if its level is enabled. */
void nethernet_log_write(const nethernet_log_category *category, nethernet_log_level level, nethernet_log_text message,
                         const nethernet_log_field *fields, size_t field_count);

/** @brief Returns the size of a text, also when it is NUL-terminated. */
size_t nethernet_log_text_size(nethernet_log_text text);

/** @brief Writes a literal message. */
#define NETHERNET_LOG_MESSAGE(category, level_, literal)                                                               \
    nethernet_log_write((category), (level_), NETHERNET_LOG_TEXT_LITERAL(literal), NULL, 0)

/** @brief Writes a literal message with fields; they are only evaluated when the level is enabled. */
#define NETHERNET_LOG_FIELDS(category, level_, literal, ...)                                                           \
    do {                                                                                                               \
        if (nethernet_log_enabled((category), (level_))) {                                                             \
            const nethernet_log_field nethernet_log_fields_list[] = {__VA_ARGS__};                                     \
            nethernet_log_write((category), (level_), NETHERNET_LOG_TEXT_LITERAL(literal), nethernet_log_fields_list,  \
                                sizeof(nethernet_log_fields_list) / sizeof(nethernet_log_field));                      \
        }                                                                                                              \
    } while (0)

NETHERNET_LOG_EXTERN_C_END

#endif /* NETHERNET_LOG_CATEGORY_H */
