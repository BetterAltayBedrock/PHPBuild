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
 * @file status.h
 * @brief Result codes returned by every fallible function.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_LOG_STATUS_H
#define NETHERNET_LOG_STATUS_H

#include "nethernet/log/linkage.h"

NETHERNET_LOG_EXTERN_C_BEGIN

/**
 * @brief Result of an operation.
 */
typedef enum nethernet_log_status {
    NETHERNET_LOG_STATUS_OK = 0,           /**< The operation completed. */
    NETHERNET_LOG_STATUS_INVALID_ARGUMENT, /**< An argument is null, out of range or inconsistent with the others. */
    NETHERNET_LOG_STATUS_INVALID_STATE,    /**< The object is not in a state that allows the operation. */
    NETHERNET_LOG_STATUS_BUFFER_TOO_SMALL, /**< The destination region cannot hold the result. */
    NETHERNET_LOG_STATUS_OUT_OF_MEMORY,    /**< The allocator failed or the memory limit was reached. */
    NETHERNET_LOG_STATUS_LIMIT_REACHED,    /**< A configured limit was exceeded, such as the number of categories. */
    NETHERNET_LOG_STATUS_MALFORMED,        /**< A text does not follow its syntax: a level, a rule or a pattern. */
    NETHERNET_LOG_STATUS_NOT_FOUND,        /**< The named sink or rule does not exist. */
    NETHERNET_LOG_STATUS_TIMED_OUT,        /**< The wait ended before the condition held. */
    NETHERNET_LOG_STATUS_IO_FAILURE,       /**< A file or stream could not be opened, written or renamed. */
    NETHERNET_LOG_STATUS_SYSTEM_FAILURE,   /**< The operating system refused a thread, an event or a log service. */
    NETHERNET_LOG_STATUS_COUNT,            /**< Number of status values. */
} nethernet_log_status;

NETHERNET_LOG_EXTERN_C_END

#endif /* NETHERNET_LOG_STATUS_H */
