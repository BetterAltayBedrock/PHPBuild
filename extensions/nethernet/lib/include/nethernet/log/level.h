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
 * @file level.h
 * @brief Severity of a record.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_LOG_LEVEL_H
#define NETHERNET_LOG_LEVEL_H

#include <stddef.h>

#include "nethernet/log/linkage.h"
#include "nethernet/log/status.h"
#include "nethernet/log/text.h"

NETHERNET_LOG_EXTERN_C_BEGIN

/**
 * @brief Severity of a record, from the most verbose to the most severe.
 *
 * The eight levels from debug to emergency are those of syslog (RFC 5424) and PSR-3; trace sits below debug for
 * output that is only useful while following one connection or one packet.
 */
typedef enum nethernet_log_level {
    NETHERNET_LOG_LEVEL_TRACE = 0,     /**< Step-by-step detail: packets, frames, state changes. */
    NETHERNET_LOG_LEVEL_DEBUG = 1,     /**< Detail useful while diagnosing. */
    NETHERNET_LOG_LEVEL_INFO = 2,      /**< Normal events worth keeping: a session opened, a pack sent. */
    NETHERNET_LOG_LEVEL_NOTICE = 3,    /**< Normal but significant events. */
    NETHERNET_LOG_LEVEL_WARNING = 4,   /**< Something unexpected that the program recovered from. */
    NETHERNET_LOG_LEVEL_ERROR = 5,     /**< An operation failed. */
    NETHERNET_LOG_LEVEL_CRITICAL = 6,  /**< A component stopped working. */
    NETHERNET_LOG_LEVEL_ALERT = 7,     /**< Action must be taken at once. */
    NETHERNET_LOG_LEVEL_EMERGENCY = 8, /**< The program is unusable. */
    NETHERNET_LOG_LEVEL_OFF = 9,       /**< As a threshold: nothing passes. Never the level of a record. */
} nethernet_log_level;

/**
 * @brief Returns the name of a level in lower case, as rules and PSR-3 write it: "trace" to "emergency", "off".
 *
 * @param level Any value.
 * @return Static text; "unknown" for values outside the enumeration.
 * @note Thread-safe.
 */
NETHERNET_LOG_API const char *nethernet_log_level_name(nethernet_log_level level);

/**
 * @brief Reads a level from its name.
 *
 * @param text      Name of the level.
 * @param out_level Level read.
 * @return NETHERNET_LOG_STATUS_OK, or NETHERNET_LOG_STATUS_MALFORMED when the text names no level.
 * @note Thread-safe.
 */
NETHERNET_LOG_NODISCARD NETHERNET_LOG_API nethernet_log_status nethernet_log_level_parse(
    nethernet_log_text text, nethernet_log_level *out_level);

NETHERNET_LOG_EXTERN_C_END

#endif /* NETHERNET_LOG_LEVEL_H */
