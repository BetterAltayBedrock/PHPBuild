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
 * @file field.h
 * @brief Named values attached to a record.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_LOG_FIELD_H
#define NETHERNET_LOG_FIELD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/log/linkage.h"
#include "nethernet/log/text.h"

NETHERNET_LOG_EXTERN_C_BEGIN

/** @brief Kind of value a field holds. */
typedef enum nethernet_log_field_type {
    NETHERNET_LOG_FIELD_TYPE_TEXT = 0,     /**< Characters. */
    NETHERNET_LOG_FIELD_TYPE_INTEGER = 1,  /**< Signed 64-bit integer. */
    NETHERNET_LOG_FIELD_TYPE_UNSIGNED = 2, /**< Unsigned 64-bit integer. */
    NETHERNET_LOG_FIELD_TYPE_REAL = 3,     /**< Double; written in the shortest form that reads back the same value. */
    NETHERNET_LOG_FIELD_TYPE_BOOLEAN = 4,  /**< true or false. */
} nethernet_log_field_type;

/** @brief Value of a field; the member in use is the one its type names. */
typedef union nethernet_log_field_value {
    nethernet_log_text text;   /**< NETHERNET_LOG_FIELD_TYPE_TEXT. */
    int64_t integer;           /**< NETHERNET_LOG_FIELD_TYPE_INTEGER. */
    uint64_t unsigned_integer; /**< NETHERNET_LOG_FIELD_TYPE_UNSIGNED. */
    double real;               /**< NETHERNET_LOG_FIELD_TYPE_REAL. */
    bool boolean;              /**< NETHERNET_LOG_FIELD_TYPE_BOOLEAN. */
} nethernet_log_field_value;

/**
 * @brief One named value of a record, written as key=value.
 */
typedef struct nethernet_log_field {
    nethernet_log_text key;          /**< Name of the field. */
    nethernet_log_field_type type;   /**< Kind of value. */
    nethernet_log_field_value value; /**< Value. */
} nethernet_log_field;

/** @brief Field with a text value given with its length. */
#define NETHERNET_LOG_TEXT(name, data_, size_)                                                                         \
    ((nethernet_log_field){.key = NETHERNET_LOG_TEXT_LITERAL(name),                                                    \
                           .type = NETHERNET_LOG_FIELD_TYPE_TEXT,                                                      \
                           .value = {.text = {.data = (data_), .size = (size_)}}})

/** @brief Field with a NUL-terminated text value. */
#define NETHERNET_LOG_STRING(name, string) NETHERNET_LOG_TEXT(name, (string), NETHERNET_LOG_TEXT_TERMINATED)

/** @brief Field with a signed integer value. */
#define NETHERNET_LOG_INTEGER(name, number)                                                                            \
    ((nethernet_log_field){.key = NETHERNET_LOG_TEXT_LITERAL(name),                                                    \
                           .type = NETHERNET_LOG_FIELD_TYPE_INTEGER,                                                   \
                           .value = {.integer = (int64_t)(number)}})

/** @brief Field with an unsigned integer value. */
#define NETHERNET_LOG_UNSIGNED(name, number)                                                                           \
    ((nethernet_log_field){.key = NETHERNET_LOG_TEXT_LITERAL(name),                                                    \
                           .type = NETHERNET_LOG_FIELD_TYPE_UNSIGNED,                                                  \
                           .value = {.unsigned_integer = (uint64_t)(number)}})

/** @brief Field with a floating-point value. */
#define NETHERNET_LOG_REAL(name, number)                                                                               \
    ((nethernet_log_field){.key = NETHERNET_LOG_TEXT_LITERAL(name), .type = NETHERNET_LOG_FIELD_TYPE_REAL,             \
                           .value = {.real = (double)(number)}})

/** @brief Field with a boolean value. */
#define NETHERNET_LOG_BOOLEAN(name, flag)                                                                              \
    ((nethernet_log_field){.key = NETHERNET_LOG_TEXT_LITERAL(name), .type = NETHERNET_LOG_FIELD_TYPE_BOOLEAN,          \
                           .value = {.boolean = (flag)}})

NETHERNET_LOG_EXTERN_C_END

#endif /* NETHERNET_LOG_FIELD_H */
