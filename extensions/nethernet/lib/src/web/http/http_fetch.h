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
 * @file http_fetch.h
 * @brief One HTTP or HTTPS request to a URL: name resolution, connection to each address in turn, deadline.
 */

#ifndef NETHERNET_WEB_HTTP_HTTP_FETCH_H
#define NETHERNET_WEB_HTTP_HTTP_FETCH_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "platform/runtime/name_resolver/name_resolver.h"
#include "security/tls/tls_profile.h"
#include "web/http/http_client.h"

/** @brief Opaque fetch in progress. */
typedef struct nethernet_http_fetch nethernet_http_fetch;

/** @brief Fetch description; every pointer is copied by nethernet_http_fetch_start(). */
typedef struct nethernet_http_fetch_setup {
    const char *url;                  /**< Absolute http or https URL. */
    const char *method;               /**< Method; null sends GET. */
    const char *content_type;         /**< Content type of the body, or null without body. */
    const void *body;                 /**< Body bytes. */
    size_t body_size;                 /**< Body size. */
    const char *headers;              /**< Further header lines, each ending with CRLF, or null. */
    const nethernet_tls_profile *tls; /**< Client profile, required for https; it must outlive the fetch. */
    size_t response_limit;            /**< Largest response accepted. */
    uint32_t timeout_ms;              /**< Deadline for resolution and the exchange together. */
} nethernet_http_fetch_setup;

/**
 * @brief Starts a fetch. Worker thread only.
 *
 * Addresses are tried in the resolver's order when a connection is refused or unreachable.
 *
 * @param resolver  Name resolver.
 * @param worker    Worker running the fetch.
 * @param allocator Provider; must outlive the fetch.
 * @param setup     Description.
 * @param handler   Outcome consumer, called once on @p worker unless the fetch is cancelled; never inside this
 *                  call.
 * @param context   Argument of @p handler.
 * @param out_fetch Receives the fetch.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT for a bad URL or a missing profile, or
 *         NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_http_fetch_start(nethernet_name_resolver *resolver, nethernet_worker *worker,
                                            const nethernet_allocator *allocator,
                                            const nethernet_http_fetch_setup *setup,
                                            nethernet_http_response_handler handler, void *context,
                                            nethernet_http_fetch **out_fetch);

/** @brief Abandons a fetch; its handler is not called. Worker thread only. */
void nethernet_http_fetch_cancel(nethernet_http_fetch *fetch);

#endif /* NETHERNET_WEB_HTTP_HTTP_FETCH_H */
