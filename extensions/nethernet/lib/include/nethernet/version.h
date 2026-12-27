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
 * @file version.h
 * @brief Library version, at compile time and at run time.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_VERSION_H
#define NETHERNET_VERSION_H

#include <stdint.h>

#include "nethernet/linkage.h"

NETHERNET_EXTERN_C_BEGIN

#define NETHERNET_VERSION_MAJOR 0 /**< Incompatible API changes. */
#define NETHERNET_VERSION_MINOR 1 /**< Compatible additions. */
#define NETHERNET_VERSION_PATCH 0 /**< Compatible fixes. */

/** @brief Version encoded as 0xMMmmpp00, comparable with relational operators. */
#define NETHERNET_VERSION_NUMBER                                                                                       \
    ((uint32_t)(((uint32_t)NETHERNET_VERSION_MAJOR << 24) | ((uint32_t)NETHERNET_VERSION_MINOR << 16) |                \
                ((uint32_t)NETHERNET_VERSION_PATCH << 8)))

/**
 * @brief Returns the version of the linked library.
 *
 * @return Version encoded like NETHERNET_VERSION_NUMBER.
 */
NETHERNET_API uint32_t nethernet_version_number(void);

/**
 * @brief Returns the version of the linked library as "major.minor.patch".
 *
 * @return Static string. Never null.
 */
NETHERNET_API const char *nethernet_version_text(void);

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_VERSION_H */
