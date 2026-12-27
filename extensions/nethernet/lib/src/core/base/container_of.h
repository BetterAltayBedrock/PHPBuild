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
 * @file container_of.h
 * @brief Recovery of an enclosing record from a pointer to one of its members.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
