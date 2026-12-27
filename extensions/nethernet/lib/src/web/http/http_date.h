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
 * @file http_date.h
 * @brief Parser of the HTTP date formats of RFC 9110: IMF-fixdate and the obsolete RFC 850 and asctime forms.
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
