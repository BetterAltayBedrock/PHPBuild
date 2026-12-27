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
 * @file random_uuid.h
 * @brief Random version 4 UUIDs in text form.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_CRYPTO_RANDOM_UUID_H
#define NETHERNET_SECURITY_CRYPTO_RANDOM_UUID_H

#include <stdbool.h>

#include "nethernet/status.h"

#define NETHERNET_UUID_TEXT_SIZE 37u /**< 36 characters and a terminator. */

/**
 * @brief Generates a random UUID such as "1b4e28ba-2fa1-41d2-883f-0016d3cca427".
 *
 * @param out       Receives the terminated text.
 * @param uppercase Use uppercase hexadecimal digits.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_random_uuid(char out[NETHERNET_UUID_TEXT_SIZE], bool uppercase);

#endif /* NETHERNET_SECURITY_CRYPTO_RANDOM_UUID_H */
