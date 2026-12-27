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
 * @file container_of.h
 * @brief Recovery of an enclosing record from a pointer to one of its members.
 */

#ifndef NETHERNET_CORE_BASE_CONTAINER_OF_H
#define NETHERNET_CORE_BASE_CONTAINER_OF_H

#include <stddef.h>

/**
 * @brief Returns the record of type @p type whose member @p member is at @p pointer.
 *
 * @param pointer Address of the member.
 * @param type    Type of the enclosing record.
 * @param member  Name of the member within @p type.
 */
#define NETHERNET_CONTAINER_OF(pointer, type, member) ((type *)(void *)((char *)(pointer) - offsetof(type, member)))

#endif /* NETHERNET_CORE_BASE_CONTAINER_OF_H */
