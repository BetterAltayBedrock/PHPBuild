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
 * @file discovery_document.h
 * @brief Reader of the discovery document that lists the Minecraft services and their settings.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_AUTHORIZATION_DISCOVERY_DOCUMENT_H
#define NETHERNET_SIGNALING_AUTHORIZATION_DISCOVERY_DOCUMENT_H

#include <stddef.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"

/** @brief Services of the document. */
#define NETHERNET_DISCOVERY_SERVICE_AUTH      "auth"
#define NETHERNET_DISCOVERY_SERVICE_SIGNALING "signaling"

/** @brief Settings of a service. */
#define NETHERNET_DISCOVERY_SETTING_SERVICE_URI "serviceUri"
#define NETHERNET_DISCOVERY_SETTING_TITLE_ID    "playFabTitleId"
#define NETHERNET_DISCOVERY_SETTING_ISSUER      "issuer"

/**
 * @brief Reads a text setting of a service in its production environment:
 * result.serviceEnvironments.<service>.prod.<setting>.
 *
 * @param allocator Provider of the token index.
 * @param text      Document.
 * @param size      Document size.
 * @param service   A NETHERNET_DISCOVERY_SERVICE_* name.
 * @param setting   A NETHERNET_DISCOVERY_SETTING_* name.
 * @param buffer    Receives the unescaped value, terminated.
 * @param capacity  Buffer size.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED when the document or the setting is missing or invalid,
 *         NETHERNET_STATUS_BUFFER_TOO_SMALL or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_discovery_document_setting(const nethernet_allocator *allocator, const char *text,
                                                      size_t size, const char *service, const char *setting,
                                                      char *buffer, size_t capacity);

#endif /* NETHERNET_SIGNALING_AUTHORIZATION_DISCOVERY_DOCUMENT_H */
