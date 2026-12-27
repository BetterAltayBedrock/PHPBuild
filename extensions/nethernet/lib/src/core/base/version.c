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
 * @file version.c
 * @brief Run-time version of the linked library.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
