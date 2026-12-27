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
 * @file default_allocator.h
 * @brief Memory provider backed by the C library, used when the application supplies none.
 */

#ifndef NETHERNET_CORE_MEMORY_DEFAULT_ALLOCATOR_H
#define NETHERNET_CORE_MEMORY_DEFAULT_ALLOCATOR_H

#include "nethernet/allocator.h"

/**
 * @brief Returns the C library provider.
 *
 * Supports any power-of-two alignment. Thread-safe.
 *
 * @return Static provider. Never null.
 */
const nethernet_allocator *nethernet_default_allocator(void);

#endif /* NETHERNET_CORE_MEMORY_DEFAULT_ALLOCATOR_H */
