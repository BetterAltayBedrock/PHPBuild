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
 * @file http_form.h
 * @brief Bodies of type application/x-www-form-urlencoded.
 */

#ifndef NETHERNET_WEB_HTTP_HTTP_FORM_H
#define NETHERNET_WEB_HTTP_HTTP_FORM_H

#include "core/encoding/text_builder.h"

/**
 * @brief Appends "name=value", preceded by "&" unless the builder is empty, percent-encoding both.
 *
 * @param builder Destination.
 * @param name    Field name.
 * @param value   Field value.
 */
void nethernet_http_form_append(nethernet_text_builder *builder, const char *name, const char *value);

#endif /* NETHERNET_WEB_HTTP_HTTP_FORM_H */
