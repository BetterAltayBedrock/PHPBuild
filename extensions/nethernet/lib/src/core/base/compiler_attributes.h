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
 * @file compiler_attributes.h
 * @brief Compiler attributes used inside the library, mapped to each supported compiler.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_BASE_COMPILER_ATTRIBUTES_H
#define NETHERNET_CORE_BASE_COMPILER_ATTRIBUTES_H

/** @brief Number of elements of an array whose size is known at compile time. */
#define NETHERNET_ARRAY_LENGTH(array) (sizeof(array) / sizeof((array)[0]))

#endif /* NETHERNET_CORE_BASE_COMPILER_ATTRIBUTES_H */
