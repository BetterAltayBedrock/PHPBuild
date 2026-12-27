/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file status.h
 * @brief Result codes returned by every fallible function.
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
