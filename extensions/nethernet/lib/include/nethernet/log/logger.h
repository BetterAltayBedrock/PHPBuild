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
 * @file logger.h
 * @brief Where libnethernet writes what happens in the network: one function of the application.
 */

#ifndef NETHERNET_LOG_LOGGER_H
#define NETHERNET_LOG_LOGGER_H

#include "nethernet/log/category.h"

NETHERNET_LOG_EXTERN_C_BEGIN

/** @brief Most categories a logger holds. */
#define NETHERNET_LOG_CATEGORY_LIMIT 16U

/** @brief Receives one record. Its texts are only valid during the call. */
typedef void (*nethernet_log_write_function)(void *user, const nethernet_log_category *category,
                                             const nethernet_log_entry *entry);

struct nethernet_log_category {
    nethernet_log_text name;            /**< Name, which must outlive the logger. */
    const nethernet_log_logger *logger; /**< Logger it belongs to. */
};

/**
 * @brief A logger. Initialize it with nethernet_log_logger_init() and keep it for as long as a runtime uses it.
 *
 * Records are written by the thread that produces them: in a runtime without workers, the one that polls it.
 */
struct nethernet_log_logger {
    nethernet_log_level level;                                       /**< Least severe level that is written. */
    nethernet_log_write_function write;                              /**< Receives the records. */
    void *user;                                                      /**< Passed to @c write. */
    nethernet_log_category categories[NETHERNET_LOG_CATEGORY_LIMIT]; /**< Categories in use. */
    size_t category_count;                                           /**< Number of them. */
};

/** @brief Prepares a logger that writes the records of @p level and above. */
void nethernet_log_logger_init(nethernet_log_logger *logger, nethernet_log_level level,
                               nethernet_log_write_function write, void *user);

NETHERNET_LOG_EXTERN_C_END

#endif /* NETHERNET_LOG_LOGGER_H */
