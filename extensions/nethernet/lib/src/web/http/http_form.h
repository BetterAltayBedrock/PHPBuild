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
 * @file http_form.h
 * @brief Bodies of type application/x-www-form-urlencoded.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
