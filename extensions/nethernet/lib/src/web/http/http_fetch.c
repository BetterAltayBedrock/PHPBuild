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
 * @file http_fetch.c
 * @brief One HTTP or HTTPS request to a URL: name resolution, connection to each address in turn, deadline.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "web/http/http_fetch.h"

#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "core/timing/timer_wheel.h"
#include "web/http/http_names.h"
#include "web/http/http_url.h"

#define HTTP_FETCH_METHOD_LIMIT 16u

struct nethernet_http_fetch {
    const nethernet_allocator *allocator;
    nethernet_worker *worker;
    nethernet_http_response_handler handler;
    void *context;
    nethernet_http_url url;
    nethernet_http_fetch_setup setup;
    nethernet_name_lookup *lookup;
    nethernet_http_request *request;
    nethernet_timer timer;
    uint64_t deadline_ms;
    nethernet_address addresses[NETHERNET_NAME_LOOKUP_ADDRESS_LIMIT];
    size_t address_count;
    size_t next_address;
    char *storage;
    size_t storage_size;
};

static void fetch_free(nethernet_http_fetch *fetch)
{
    nethernet_timer_wheel_cancel(nethernet_worker_timers(fetch->worker), &fetch->timer);

    if (fetch->storage != NULL) {
        nethernet_release(fetch->allocator, fetch->storage, fetch->storage_size);
    }

    nethernet_release(fetch->allocator, fetch, sizeof(*fetch));
}

static void fetch_complete(nethernet_http_fetch *fetch, const nethernet_status status,
                           const nethernet_http_message *response)
{
    fetch->handler(fetch->context, status, response);
    fetch_free(fetch);
}

static void fetch_abort_parts(nethernet_http_fetch *fetch)
{
    if (fetch->lookup != NULL) {
        nethernet_name_lookup_cancel(fetch->lookup);
        fetch->lookup = NULL;
    }

    if (fetch->request != NULL) {
        nethernet_http_request_cancel(fetch->request);
        fetch->request = NULL;
    }
}

static void fetch_timed_out(nethernet_timer *timer, void *context)
{
    (void)timer;
    nethernet_http_fetch *fetch = context;
    fetch_abort_parts(fetch);
    fetch_complete(fetch, NETHERNET_STATUS_TIMED_OUT, NULL);
}

static nethernet_status fetch_connect_next(nethernet_http_fetch *fetch);

static void fetch_on_response(void *context, const nethernet_status status, const nethernet_http_message *response)
{
    nethernet_http_fetch *fetch = context;
    fetch->request = NULL;
    const bool retry = (status == NETHERNET_STATUS_CONNECTION_REFUSED || status == NETHERNET_STATUS_UNREACHABLE) &&
                       fetch->next_address < fetch->address_count;

    if (retry && fetch_connect_next(fetch) == NETHERNET_STATUS_OK) {
        return;
    }

    fetch_complete(fetch, status, response);
}

static nethernet_status fetch_connect_next(nethernet_http_fetch *fetch)
{
    const uint64_t now = nethernet_monotonic_clock_now_ms();
    const uint32_t remaining = fetch->deadline_ms > now ? (uint32_t)(fetch->deadline_ms - now) : 1;
    nethernet_http_request_setup request = {
        .remote = fetch->addresses[fetch->next_address++],
        .host = fetch->url.authority,
        .tls = fetch->url.https ? fetch->setup.tls : NULL,
        .method = fetch->setup.method,
        .target = fetch->url.target,
        .content_type = fetch->setup.content_type,
        .body = fetch->setup.body,
        .body_size = fetch->setup.body_size,
        .response_limit = fetch->setup.response_limit,
        .timeout_ms = remaining,
        .headers = fetch->setup.headers,
    };
    nethernet_status status = NETHERNET_STATUS_UNREACHABLE;

    while (status != NETHERNET_STATUS_OK) {
        status = nethernet_http_request_start(fetch->worker, fetch->allocator, &request, fetch_on_response, fetch,
                                              &fetch->request);

        if (status == NETHERNET_STATUS_OK || fetch->next_address >= fetch->address_count) {
            break;
        }

        request.remote = fetch->addresses[fetch->next_address++];
    }

    return status;
}

static void fetch_on_addresses(void *context, nethernet_status status, const nethernet_address *addresses,
                               const size_t count)
{
    nethernet_http_fetch *fetch = context;
    fetch->lookup = NULL;

    if (status == NETHERNET_STATUS_OK) {
        memcpy(fetch->addresses, addresses, count * sizeof(nethernet_address));
        fetch->address_count = count;
        status = fetch_connect_next(fetch);
    }

    if (status != NETHERNET_STATUS_OK) {
        fetch_complete(fetch, status, NULL);
    }
}

/* Copies the method, headers, content type and body into one block owned by the fetch. */
static nethernet_status fetch_copy_setup(nethernet_http_fetch *fetch, const nethernet_http_fetch_setup *setup)
{
    const char *method = setup->method != NULL ? setup->method : NETHERNET_HTTP_METHOD_GET;
    size_t method_size = 0;
    size_t headers_size = 0;
    size_t type_size = 0;

    if (!nethernet_bounded_measure(method, HTTP_FETCH_METHOD_LIMIT, &method_size) ||
        (setup->headers != NULL && !nethernet_bounded_measure(setup->headers, NETHERNET_TEXT_LIMIT, &headers_size)) ||
        (setup->content_type != NULL &&
         !nethernet_bounded_measure(setup->content_type, NETHERNET_TEXT_LIMIT, &type_size))) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    /* Each copy keeps its terminator. */
    method_size += 1;
    headers_size += setup->headers != NULL ? 1u : 0u;
    type_size += setup->content_type != NULL ? 1u : 0u;
    fetch->storage_size = method_size + headers_size + type_size + setup->body_size;
    fetch->storage = nethernet_allocate(fetch->allocator, fetch->storage_size, 1);

    if (fetch->storage == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    char *cursor = fetch->storage;
    fetch->setup = *setup;
    fetch->setup.method = memcpy(cursor, method, method_size);
    cursor += method_size;
    fetch->setup.headers = headers_size > 0 ? memcpy(cursor, setup->headers, headers_size) : NULL;
    cursor += headers_size;
    fetch->setup.content_type = type_size > 0 ? memcpy(cursor, setup->content_type, type_size) : NULL;
    cursor += type_size;
    fetch->setup.body = setup->body_size > 0 ? memcpy(cursor, setup->body, setup->body_size) : NULL;
    fetch->setup.url = NULL;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_http_fetch_start(nethernet_name_resolver *resolver, nethernet_worker *worker,
                                            const nethernet_allocator *allocator,
                                            const nethernet_http_fetch_setup *setup,
                                            const nethernet_http_response_handler handler, void *context,
                                            nethernet_http_fetch **out_fetch)
{
    *out_fetch = NULL;

    if (resolver == NULL || setup == NULL || handler == NULL || setup->response_limit == 0 ||
        (setup->body == NULL && setup->body_size > 0)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_http_fetch *fetch = nethernet_allocate_zeroed(allocator, sizeof(*fetch), _Alignof(nethernet_http_fetch));

    if (fetch == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    fetch->allocator = allocator;
    fetch->worker = worker;
    fetch->handler = handler;
    fetch->context = context;
    nethernet_timer_init(&fetch->timer, fetch_timed_out, fetch);
    nethernet_status status = nethernet_http_url_parse(setup->url, &fetch->url) == NETHERNET_STATUS_OK &&
                              (!fetch->url.https || setup->tls != NULL) ? fetch_copy_setup(fetch, setup)
                                                                        : NETHERNET_STATUS_INVALID_ARGUMENT;

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_name_lookup_start(resolver, worker, fetch->url.host, fetch->url.port, fetch_on_addresses,
                                             fetch, &fetch->lookup);
    }

    if (status != NETHERNET_STATUS_OK) {
        fetch_free(fetch);

        return status;
    }

    fetch->deadline_ms = nethernet_monotonic_clock_now_ms() + setup->timeout_ms;
    nethernet_timer_wheel_arm(nethernet_worker_timers(worker), &fetch->timer, fetch->deadline_ms);
    *out_fetch = fetch;

    return NETHERNET_STATUS_OK;
}

void nethernet_http_fetch_cancel(nethernet_http_fetch *fetch)
{
    fetch_abort_parts(fetch);
    fetch_free(fetch);
}
