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
 * @file rfc3339_time.h
 * @brief Reading of RFC 3339 timestamps such as "2026-12-04T18:41:07.1234567Z".
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_ENCODING_RFC3339_TIME_H
#define NETHERNET_CORE_ENCODING_RFC3339_TIME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Converts a timestamp to Unix seconds; fractions are dropped and offsets applied.
 *
 * @param text        Timestamp; not necessarily terminated.
 * @param size        Text size.
 * @param out_seconds Receives the Unix time.
 * @return True for a valid timestamp between the years 1970 and 9999.
 */
bool nethernet_rfc3339_time_parse(const char *text, size_t size, int64_t *out_seconds);

#endif /* NETHERNET_CORE_ENCODING_RFC3339_TIME_H */
