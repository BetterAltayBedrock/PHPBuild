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
 * @file default_allocator.h
 * @brief Memory provider backed by the C library, used when the application supplies none.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
