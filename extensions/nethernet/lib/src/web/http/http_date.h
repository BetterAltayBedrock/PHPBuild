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
 * @file http_date.h
 * @brief Parser of the HTTP date formats of RFC 9110: IMF-fixdate and the obsolete RFC 850 and asctime forms.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_WEB_HTTP_HTTP_DATE_H
#define NETHERNET_WEB_HTTP_HTTP_DATE_H

#include <stdbool.h>
#include <stdint.h>

#include "core/encoding/text_view.h"

/**
 * @brief Converts the value of a Date header to Unix seconds.
 *
 * The day name is not checked against the date. Two-digit years of the RFC 850 form below 70 belong to the
 * 2000s.
 *
 * @param text        Header value without surrounding spaces.
 * @param out_seconds Receives the Unix time; unchanged on failure.
 * @return True for a valid date from 1970 on.
 */
bool nethernet_http_date_parse(nethernet_text_view text, int64_t *out_seconds);

#endif /* NETHERNET_WEB_HTTP_HTTP_DATE_H */
