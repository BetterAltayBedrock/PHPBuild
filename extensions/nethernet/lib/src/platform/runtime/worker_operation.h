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
 * @file worker_operation.h
 * @brief Work in progress on a worker that has to end before the worker goes away.
 */

#ifndef NETHERNET_PLATFORM_RUNTIME_WORKER_OPERATION_H
#define NETHERNET_PLATFORM_RUNTIME_WORKER_OPERATION_H

/**
 * @brief Work that holds sockets or timers of a worker until it ends, embedded in its record.
 *
 * Nothing runs a timer or a socket of a runtime that is being destroyed, so what is still listed then would never
 * end; nethernet_runtime_destroy() ends it instead.
 */
typedef struct nethernet_worker_operation {
    struct nethernet_worker_operation *previous; /**< Previous operation of the worker. */
    struct nethernet_worker_operation *next;     /**< Next operation of the worker. */

    /**
     * @brief Ends the operation at once, on its worker, after it was taken off the list; null while not listed.
     *
     * @param operation This operation.
     */
    void (*abort)(struct nethernet_worker_operation *operation);
} nethernet_worker_operation;

#endif /* NETHERNET_PLATFORM_RUNTIME_WORKER_OPERATION_H */
