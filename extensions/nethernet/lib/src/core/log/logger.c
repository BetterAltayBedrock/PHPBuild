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
 * @file logger.c
 * @brief The logger of libnethernet: checks the level and hands the record to the application.
 */

#include "nethernet/log/logger.h"

#include <string.h>

#include "core/base/unknown_name.h"

static const char *const level_names[] = {
    "trace", "debug", "info", "notice", "warning", "error", "critical", "alert", "emergency", "off",
};

size_t nethernet_log_text_size(const nethernet_log_text text)
{
    if (text.size != NETHERNET_LOG_TEXT_TERMINATED) {
        return text.size;
    }

    return text.data != NULL ? strlen(text.data) : 0;
}

const char *nethernet_log_level_name(const nethernet_log_level level)
{
    return (unsigned)level <= (unsigned)NETHERNET_LOG_LEVEL_OFF ? level_names[level] : NETHERNET_NAME_UNKNOWN;
}

nethernet_log_status nethernet_log_level_parse(const nethernet_log_text text, nethernet_log_level *out_level)
{
    const size_t size = nethernet_log_text_size(text);

    for (unsigned level = 0; level <= (unsigned)NETHERNET_LOG_LEVEL_OFF; level++) {
        if (strlen(level_names[level]) == size && memcmp(level_names[level], text.data, size) == 0) {
            *out_level = (nethernet_log_level)level;

            return NETHERNET_LOG_STATUS_OK;
        }
    }

    return NETHERNET_LOG_STATUS_MALFORMED;
}

void nethernet_log_logger_init(nethernet_log_logger *logger, const nethernet_log_level level,
                               const nethernet_log_write_function write, void *user)
{
    memset(logger, 0, sizeof(*logger));
    logger->level = level;
    logger->write = write;
    logger->user = user;
}

nethernet_log_status nethernet_log_logger_category(nethernet_log_logger *logger, const nethernet_log_text name,
                                                   nethernet_log_category **out_category)
{
    const size_t size = nethernet_log_text_size(name);

    for (size_t index = 0; index < logger->category_count; index++) {
        const nethernet_log_text known = logger->categories[index].name;

        if (known.size == size && memcmp(known.data, name.data, size) == 0) {
            *out_category = &logger->categories[index];

            return NETHERNET_LOG_STATUS_OK;
        }
    }

    if (logger->category_count == NETHERNET_LOG_CATEGORY_LIMIT) {
        return NETHERNET_LOG_STATUS_LIMIT_REACHED;
    }

    nethernet_log_category *const category = &logger->categories[logger->category_count++];

    category->name = (nethernet_log_text){.data = name.data, .size = size};
    category->logger = logger;
    *out_category = category;

    return NETHERNET_LOG_STATUS_OK;
}

bool nethernet_log_enabled(const nethernet_log_category *category, const nethernet_log_level level)
{
    return category != NULL && level >= category->logger->level && level < NETHERNET_LOG_LEVEL_OFF;
}

void nethernet_log_write(const nethernet_log_category *category, const nethernet_log_level level,
                         const nethernet_log_text message, const nethernet_log_field *fields, const size_t field_count)
{
    if (!nethernet_log_enabled(category, level)) {
        return;
    }

    const nethernet_log_entry entry = {.level = level, .message = message, .fields = fields,
                                       .field_count = field_count};

    category->logger->write(category->logger->user, category, &entry);
}
