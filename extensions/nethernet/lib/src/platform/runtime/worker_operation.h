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
 * @file worker_operation.h
 * @brief Work in progress on a worker that has to end before the worker goes away.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
