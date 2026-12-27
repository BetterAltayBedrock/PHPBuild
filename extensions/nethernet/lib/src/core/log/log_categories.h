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
 * @file log_categories.h
 * @brief Categories of libnethernet in the logger of the application.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_LOG_LOG_CATEGORIES_H
#define NETHERNET_CORE_LOG_LOG_CATEGORIES_H

#include "nethernet/log/category.h"
#include "nethernet/log/logger.h"
#include "nethernet/status.h"

/** @brief Category names of libnethernet. */
#define NETHERNET_LOG_NAME_RUNTIME  "net.runtime"
#define NETHERNET_LOG_NAME_LISTENER "net.listener"
#define NETHERNET_LOG_NAME_SESSION  "net.session"
#define NETHERNET_LOG_NAME_LAN      "net.lan"
#define NETHERNET_LOG_NAME_XBOX     "net.xbox"
#define NETHERNET_LOG_NAME_DIAL     "net.dial"

/** @brief Component a record of libnethernet comes from. */
typedef enum nethernet_log_category_id {
    NETHERNET_LOG_RUNTIME = 0,    /**< Runtime and workers. */
    NETHERNET_LOG_LISTENER,       /**< Listeners. */
    NETHERNET_LOG_SESSION,        /**< Sessions: ICE, DTLS, SCTP and their channels. */
    NETHERNET_LOG_LAN,            /**< LAN discovery and signaling. */
    NETHERNET_LOG_XBOX,           /**< Xbox sign-in, session directory and signaling. */
    NETHERNET_LOG_DIAL,           /**< Outgoing connections. */
    NETHERNET_LOG_CATEGORY_COUNT, /**< Number of categories. */
} nethernet_log_category_id;

/** @brief The categories of libnethernet in one logger; every one is null when the application gave no logger. */
typedef struct nethernet_log_categories {
    nethernet_log_category *by_id[NETHERNET_LOG_CATEGORY_COUNT]; /**< By nethernet_log_category_id. */
} nethernet_log_categories;

/**
 * @brief Looks up the categories of libnethernet in a logger.
 *
 * @param categories Categories to fill.
 * @param logger     Logger of the application, or null for none.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_LIMIT_REACHED when the logger holds no more categories.
 */
nethernet_status nethernet_log_categories_init(nethernet_log_categories *categories, nethernet_log_logger *logger);

/**
 * @brief Returns one category.
 *
 * @param categories Categories, or null.
 * @param id         Component.
 * @return The category, or null when there is no logger: every nethernet_log function accepts null.
 * @note Thread-safe.
 */
nethernet_log_category *nethernet_log_categories_get(const nethernet_log_categories *categories,
                                                     nethernet_log_category_id id);

#endif /* NETHERNET_CORE_LOG_LOG_CATEGORIES_H */
