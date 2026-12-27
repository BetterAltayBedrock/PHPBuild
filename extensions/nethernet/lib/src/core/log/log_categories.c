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
 * @file log_categories.c
 * @brief Categories of libnethernet in the logger of the application.
 */

#include "core/log/log_categories.h"

#include <assert.h>
#include <string.h>

#include "core/base/compiler_attributes.h"

static const char *const log_category_names[] = {
    NETHERNET_LOG_NAME_RUNTIME,
    NETHERNET_LOG_NAME_LISTENER,
    NETHERNET_LOG_NAME_SESSION,
    NETHERNET_LOG_NAME_LAN,
    NETHERNET_LOG_NAME_XBOX,
    NETHERNET_LOG_NAME_DIAL,
};

static_assert(NETHERNET_ARRAY_LENGTH(log_category_names) == (size_t)NETHERNET_LOG_CATEGORY_COUNT,
              "every category needs a name");

nethernet_status nethernet_log_categories_init(nethernet_log_categories *categories, nethernet_log_logger *logger)
{
    memset(categories, 0, sizeof(*categories));

    if (logger == NULL) {
        return NETHERNET_STATUS_OK;
    }

    for (size_t id = 0; id < NETHERNET_LOG_CATEGORY_COUNT; id++) {
        const nethernet_log_status status = nethernet_log_logger_category(
            logger, NETHERNET_LOG_TEXT_STRING(log_category_names[id]), &categories->by_id[id]);

        if (status != NETHERNET_LOG_STATUS_OK) {
            memset(categories, 0, sizeof(*categories));

            return status == NETHERNET_LOG_STATUS_OUT_OF_MEMORY ? NETHERNET_STATUS_OUT_OF_MEMORY
                                                                : NETHERNET_STATUS_LIMIT_REACHED;
        }
    }

    return NETHERNET_STATUS_OK;
}

nethernet_log_category *nethernet_log_categories_get(const nethernet_log_categories *categories,
                                                     const nethernet_log_category_id id)
{
    if (categories == NULL || (unsigned)id >= (unsigned)NETHERNET_LOG_CATEGORY_COUNT) {
        return NULL;
    }

    return categories->by_id[id];
}
