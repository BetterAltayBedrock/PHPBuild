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
 * @file test_http_message.c
 * @brief Tests for the HTTP reader and writer.
 */

#include <stdio.h>
#include <string.h>

#include "web/http/http_reader.h"
#include "web/http/http_writer.h"
#include "counting_allocator.h"
#include "unity.h"

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_http_reader reader;

void setUp(void)
{
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
}

void tearDown(void)
{
    nethernet_http_reader_release(&reader);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static nethernet_status feed(const char *text)
{
    return nethernet_http_reader_feed(&reader, (const uint8_t *)text, strlen(text));
}

static void test_request_arrives_in_pieces(void)
{
    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_REQUEST, 4096);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          feed("POST /v1/join/123 HTTP/1.1\r\nHost: x\r\nContent-Type:  application/sdp \r\n"));
    TEST_ASSERT_NULL(nethernet_http_reader_message(&reader));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, feed("content-length: 5\r\n\r\nv="));
    TEST_ASSERT_NULL(nethernet_http_reader_message(&reader));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, feed("0\r\n"));
    const nethernet_http_message *message = nethernet_http_reader_message(&reader);
    TEST_ASSERT_NOT_NULL(message);
    TEST_ASSERT_TRUE(nethernet_text_view_equals(message->method, "POST"));
    TEST_ASSERT_TRUE(nethernet_text_view_equals(message->target, "/v1/join/123"));
    TEST_ASSERT_EQUAL_UINT8(1, message->minor_version);
    TEST_ASSERT_TRUE(nethernet_text_view_equals(nethernet_http_message_header(message, "CONTENT-TYPE"),
                                                "application/sdp"));
    TEST_ASSERT_EQUAL_size_t(5, message->body_size);
    TEST_ASSERT_EQUAL_MEMORY("v=0\r\n", message->body, 5);
    TEST_ASSERT_NULL(nethernet_http_message_header(message, "Missing").data);
}

static void test_path_leaves_the_query_out(void)
{
    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_REQUEST, 4096);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, feed("GET /v1/join?version=1.26.71&id=7 HTTP/1.1\r\n\r\n"));
    const nethernet_http_message *message = nethernet_http_reader_message(&reader);
    TEST_ASSERT_NOT_NULL(message);
    TEST_ASSERT_TRUE(nethernet_text_view_equals(nethernet_http_message_path(message), "/v1/join"));
    nethernet_http_reader_release(&reader);

    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_REQUEST, 4096);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, feed("GET /v1/join HTTP/1.1\r\n\r\n"));
    message = nethernet_http_reader_message(&reader);
    TEST_ASSERT_NOT_NULL(message);
    TEST_ASSERT_TRUE(nethernet_text_view_equals(nethernet_http_message_path(message), "/v1/join"));
}

/* The game opens with TLS and only tries plain HTTP once that was refused. */
static void test_a_tls_client_is_refused_at_its_first_bytes(void)
{
    const uint8_t client_hello[] = {0x16, 0x03, 0x01, 0x02, 0x00, 0x01};
    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_REQUEST, 4096);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_http_reader_feed(&reader, client_hello, sizeof(client_hello)));
    nethernet_http_reader_release(&reader);

    const uint8_t zero = 0;
    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_REQUEST, 4096);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_http_reader_feed(&reader, &zero, 1));
}

static void test_responses_with_chunked_and_close_delimited_bodies(void)
{
    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_RESPONSE, 4096);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          feed("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n4\r\nWiki\r\n"));
    TEST_ASSERT_NULL(nethernet_http_reader_message(&reader));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, feed("5;ext=1\r\npedia\r\n0\r\nTrailer: x\r\n\r\n"));
    const nethernet_http_message *message = nethernet_http_reader_message(&reader);
    TEST_ASSERT_NOT_NULL(message);
    TEST_ASSERT_EQUAL_UINT16(200, message->status);
    TEST_ASSERT_EQUAL_size_t(9, message->body_size);
    TEST_ASSERT_EQUAL_MEMORY("Wikipedia", message->body, 9);
    nethernet_http_reader_release(&reader);

    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_RESPONSE, 4096);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, feed("HTTP/1.0 404 Not Found\r\n\r\nno"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, feed("pe"));
    TEST_ASSERT_NULL(nethernet_http_reader_message(&reader));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_http_reader_finish(&reader));
    message = nethernet_http_reader_message(&reader);
    TEST_ASSERT_EQUAL_UINT16(404, message->status);
    TEST_ASSERT_EQUAL_size_t(4, message->body_size);
    nethernet_http_reader_release(&reader);

    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_RESPONSE, 4096);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, feed("HTTP/1.1 204 No Content\r\n\r\n"));
    TEST_ASSERT_NOT_NULL(nethernet_http_reader_message(&reader));
}

static void test_rejects_malformed_and_oversized_messages(void)
{
    const char *requests[] = {
        "GET\r\n\r\n",
        "GET / HTTP/2.0\r\n\r\n",
        "GET / HTTP/1.1\r\nBad Header: x\r\n\r\n",
        "GET / HTTP/1.1\r\n folded\r\n\r\n",
        "GE(T / HTTP/1.1\r\n\r\n",
        "POST / HTTP/1.1\r\nContent-Length: x\r\n\r\n",
        "POST / HTTP/1.1\r\nTransfer-Encoding: gzip\r\n\r\n",
        "POST / HTTP/1.1\r\nContent-Length: 1\r\ncontent-length: 2\r\n\r\na",
        "POST / HTTP/1.1\r\nTransfer-Encoding: chunked\r\nTransfer-Encoding: gzip\r\n\r\n",
        "POST / HTTP/1.1\r\nTransfer-Encoding: chunked\r\nContent-Length: 1\r\n\r\n",
        "GET / HTTP/1.1\r\nX-Value: a\x01z\r\n\r\n",
        "GET / HTTP/1.1\r\nX-Value: a\rb\r\n\r\n",
        "GET / HTTP/1.1\r\nX-Value: a\x7f\r\n\r\n",
    };

    for (size_t index = 0; index < sizeof(requests) / sizeof(requests[0]); ++index) {
        nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_REQUEST, 4096);
        TEST_ASSERT_EQUAL_INT_MESSAGE(NETHERNET_STATUS_MALFORMED, feed(requests[index]), requests[index]);
        nethernet_http_reader_release(&reader);
    }

    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_REQUEST, 64);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MESSAGE_TOO_LARGE, feed("POST / HTTP/1.1\r\nContent-Length: 100\r\n\r\n"));
    nethernet_http_reader_release(&reader);
    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_REQUEST, 16);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MESSAGE_TOO_LARGE, feed("GET /very/long/target HTTP/1.1\r\n"));
    nethernet_http_reader_release(&reader);
    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_RESPONSE, 4096);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, feed("HTTP/1.1 2000 OK\r\n\r\n"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_http_reader_finish(&reader));
}

static void test_writer_formats_heads(void)
{
    char buffer[512];
    nethernet_text_builder builder;
    nethernet_text_builder_init(&builder, buffer, sizeof(buffer));
    nethernet_http_write_request_head(&builder, "POST", "example.org:19132", "/v1/join/7", "application/sdp", 42,
                                      "X-Test: 1\r\n");
    TEST_ASSERT_TRUE(nethernet_text_builder_finish(&builder));
    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_REQUEST, 4096);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, feed(buffer));
    TEST_ASSERT_NULL(nethernet_http_reader_message(&reader));
    TEST_ASSERT_NOT_NULL(strstr(buffer, "Content-Length: 42\r\n"));
    TEST_ASSERT_NOT_NULL(strstr(buffer, "\r\nX-Test: 1\r\n\r\n"));
    nethernet_http_reader_release(&reader);

    nethernet_text_builder_init(&builder, buffer, sizeof(buffer));
    nethernet_http_write_response_head(&builder, 404, "application/json", 0, NULL);
    TEST_ASSERT_TRUE(nethernet_text_builder_finish(&builder));
    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_RESPONSE, 4096);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, feed(buffer));
    TEST_ASSERT_EQUAL_UINT16(404, nethernet_http_reader_message(&reader)->status);
    TEST_ASSERT_EQUAL_STRING("Too Many Requests", nethernet_http_reason_phrase(429));
    TEST_ASSERT_EQUAL_STRING("Unknown", nethernet_http_reason_phrase(299));
}

/* The announcement of chunks costs nothing: memory follows the bytes that arrive. */
static void test_a_chunked_head_reserves_no_body(void)
{
    enum { limit = 64 * 1024 };
    static char chunk[5 + 1024 + 2 + 1];
    memset(chunk, 'a', sizeof(chunk));
    memcpy(chunk, "400\r\n", 5);
    memcpy(chunk + 5 + 1024, "\r\n", 3);
    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_REQUEST, limit);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, feed("POST / HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n"));
    TEST_ASSERT_LESS_OR_EQUAL_size_t(4096, counter.live_bytes);

    nethernet_status status = NETHERNET_STATUS_OK;
    size_t sent = 0;

    for (; status == NETHERNET_STATUS_OK && sent < (size_t)2 * limit; sent += sizeof(chunk) - 1) {
        status = feed(chunk);
        TEST_ASSERT_LESS_OR_EQUAL_size_t(limit, counter.live_bytes);
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MESSAGE_TOO_LARGE, status);
    TEST_ASSERT_LESS_OR_EQUAL_size_t(limit + sizeof(chunk), sent);
}

/* A body that arrives one byte at a time is examined once, not from the start on every byte. */
static void test_trickled_messages(void)
{
    enum { chunk_count = 2048, chunk_size = 128 };
    static char response[(chunk_count * (chunk_size + 8)) + 256];
    size_t size = (size_t)snprintf(response, sizeof(response), "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n");

    for (size_t chunk = 0; chunk < chunk_count; ++chunk) {
        size += (size_t)snprintf(response + size, sizeof(response) - size, "%x\r\n", (unsigned)chunk_size);
        memset(response + size, 'a' + (int)(chunk % 26), chunk_size);
        size += chunk_size;
        memcpy(response + size, "\r\n", 2);
        size += 2;
    }

    size += (size_t)snprintf(response + size, sizeof(response) - size, "0\r\nX-Trailer: 1\r\n\r\n");
    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_RESPONSE, 1024u * 1024u);

    for (size_t index = 0; index < size; ++index) {
        TEST_ASSERT_NULL(nethernet_http_reader_message(&reader));
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_http_reader_feed(&reader, (const uint8_t *)response + index, 1));
    }

    const nethernet_http_message *message = nethernet_http_reader_message(&reader);
    TEST_ASSERT_NOT_NULL(message);
    TEST_ASSERT_EQUAL_UINT16(200, message->status);
    TEST_ASSERT_EQUAL_size_t((size_t)chunk_count * chunk_size, message->body_size);
    TEST_ASSERT_EQUAL_UINT8('a', message->body[0]);
    TEST_ASSERT_EQUAL_UINT8('a' + ((chunk_count - 1) % 26), message->body[message->body_size - 1]);
    TEST_ASSERT_TRUE(nethernet_text_view_equals(nethernet_http_message_header(message, "transfer-encoding"),
                                                "chunked"));
    nethernet_http_reader_release(&reader);

    static const char request[] = "POST /v1/join/7 HTTP/1.1\r\nHost: a\r\nContent-Length: 5\r\n\r\nhello";
    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_REQUEST, 4096);

    for (size_t index = 0; index + 1 < sizeof(request); ++index) {
        TEST_ASSERT_NULL(nethernet_http_reader_message(&reader));
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_http_reader_feed(&reader, (const uint8_t *)request + index, 1));
    }

    message = nethernet_http_reader_message(&reader);
    TEST_ASSERT_NOT_NULL(message);
    TEST_ASSERT_TRUE(nethernet_text_view_equals(message->target, "/v1/join/7"));
    TEST_ASSERT_EQUAL_size_t(5, message->body_size);
    TEST_ASSERT_EQUAL_MEMORY("hello", message->body, 5);
    nethernet_http_reader_release(&reader);

    /* A chunk-size line and a trailer line have to end within their limits. */
    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_RESPONSE, 65536);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, feed("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"));
    static char digits[600];
    memset(digits, '0', sizeof(digits) - 1);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, feed(digits));
    nethernet_http_reader_release(&reader);
    nethernet_http_reader_init(&reader, &allocator, NETHERNET_HTTP_READ_RESPONSE, 65536);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, feed("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n"));
    static char trailer[9000];
    memset(trailer, 'x', sizeof(trailer) - 1);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, feed(trailer));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_request_arrives_in_pieces);
    RUN_TEST(test_path_leaves_the_query_out);
    RUN_TEST(test_a_tls_client_is_refused_at_its_first_bytes);
    RUN_TEST(test_responses_with_chunked_and_close_delimited_bodies);
    RUN_TEST(test_rejects_malformed_and_oversized_messages);
    RUN_TEST(test_a_chunked_head_reserves_no_body);
    RUN_TEST(test_trickled_messages);
    RUN_TEST(test_writer_formats_heads);

    return UNITY_END();
}
