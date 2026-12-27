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
 * @file version.c
 * @brief Run-time version of the linked library.
 */

#include "nethernet/version.h"

#define NETHERNET_VERSION_STRINGIZE_TEXT(value) #value
#define NETHERNET_VERSION_STRINGIZE(value)      NETHERNET_VERSION_STRINGIZE_TEXT(value)

uint32_t nethernet_version_number(void)
{
    return NETHERNET_VERSION_NUMBER;
}

const char *nethernet_version_text(void)
{
    return NETHERNET_VERSION_STRINGIZE(NETHERNET_VERSION_MAJOR) "."
           NETHERNET_VERSION_STRINGIZE(NETHERNET_VERSION_MINOR) "."
           NETHERNET_VERSION_STRINGIZE(NETHERNET_VERSION_PATCH);
}
