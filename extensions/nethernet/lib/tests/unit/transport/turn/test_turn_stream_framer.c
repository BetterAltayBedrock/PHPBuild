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
 * @file test_turn_stream_framer.c
 * @brief Tests of the framing of TURN messages on a stream.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "transport/turn/turn_stream_framer.h"
#include "unity.h"

static nethernet_turn_stream_framer framer;
static uint8_t delivered[8][64];
static size_t delivered_sizes[8];
static size_t delivered_count;

static void on_message(void *context, const uint8_t *data, const size_t size)
{
    (void)context;
    TEST_ASSERT_LESS_THAN_size_t(8, delivered_count);
    TEST_ASSERT_LESS_OR_EQUAL_size_t(sizeof(delivered[0]), size);
    memcpy(delivered[delivered_count], data, size);
    delivered_sizes[delivered_count++] = size;
}

void setUp(void)
{
    nethernet_turn_stream_framer_init(&framer);
    delivered_count = 0;
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

/* A Binding request with eight bytes of attributes and ChannelData with five bytes, padded to eight. */
static const uint8_t stream[] = {
    0x00, 0x01, 0x00, 0x08, 0x21, 0x12, 0xa4, 0x42, 1,    2,    3,    4,    5,    6,    7,
    8,    9,    10,   11,   12,   0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x11, 0x22, 0x40, 0x00,
    0x00, 0x05, 'h',  'e',  'l',  'l',  'o',  0,    0,    0,    0x40, 0x01, 0x00, 0x00,
};

static void check_stream(void)
{
    TEST_ASSERT_EQUAL_size_t(3, delivered_count);
    TEST_ASSERT_EQUAL_size_t(28, delivered_sizes[0]);
    TEST_ASSERT_EQUAL_MEMORY(stream, delivered[0], 28);
    TEST_ASSERT_EQUAL_size_t(9, delivered_sizes[1]);
    TEST_ASSERT_EQUAL_MEMORY(stream + 28, delivered[1], 9);
    TEST_ASSERT_EQUAL_size_t(4, delivered_sizes[2]);
    TEST_ASSERT_EQUAL_MEMORY(stream + 40, delivered[2], 4);
}

static void test_whole_messages_are_delivered(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_stream_framer_feed(&framer, stream, sizeof(stream), on_message, NULL));
    check_stream();
}

static void test_messages_split_at_every_byte(void)
{
    for (size_t split = 1; split < sizeof(stream); ++split) {
        setUp();
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_turn_stream_framer_feed(&framer, stream, split, on_message, NULL));
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_turn_stream_framer_feed(&framer, stream + split, sizeof(stream) - split,
                                                                on_message, NULL));
        check_stream();
    }
}

static void test_single_bytes_are_assembled(void)
{
    for (size_t index = 0; index < sizeof(stream); ++index) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_turn_stream_framer_feed(&framer, stream + index, 1, on_message, NULL));
    }

    check_stream();
}

static void test_oversized_messages_are_skipped(void)
{
    static uint8_t large[4 + 8000];
    large[0] = 0x40;
    large[2] = (uint8_t)(8000 >> 8);
    large[3] = (uint8_t)(8000 & 0xff);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_stream_framer_feed(&framer, large, 3000, on_message, NULL));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_stream_framer_feed(&framer, large + 3000, sizeof(large) - 3000, on_message,
                                                            NULL));
    TEST_ASSERT_EQUAL_size_t(0, delivered_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_stream_framer_feed(&framer, stream, sizeof(stream), on_message, NULL));
    check_stream();

    setUp();
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_turn_stream_framer_feed(&framer, large, 2, on_message, NULL));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_stream_framer_feed(&framer, large + 2, sizeof(large) - 2, on_message, NULL));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_stream_framer_feed(&framer, large, sizeof(large), on_message, NULL));
    TEST_ASSERT_EQUAL_size_t(0, delivered_count);
}

static void test_other_content_is_malformed(void)
{
    static const uint8_t tls_record[] = {0x80, 0x03, 0x00, 0x04, 1, 2, 3, 4};
    static const uint8_t odd_stun[] = {0x00, 0x01, 0x00, 0x03, 0x21, 0x12, 0xa4, 0x42};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_turn_stream_framer_feed(&framer, tls_record, sizeof(tls_record), on_message, NULL));
    setUp();
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_turn_stream_framer_feed(&framer, odd_stun, sizeof(odd_stun), on_message, NULL));
    setUp();
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_stream_framer_feed(&framer, tls_record, 2, on_message, NULL));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_turn_stream_framer_feed(&framer, tls_record + 2, 6, on_message, NULL));
    TEST_ASSERT_EQUAL_size_t(0, delivered_count);
}

static void test_padding(void)
{
    TEST_ASSERT_EQUAL_size_t(0, nethernet_turn_stream_padding(8));
    TEST_ASSERT_EQUAL_size_t(3, nethernet_turn_stream_padding(9));
    TEST_ASSERT_EQUAL_size_t(1, nethernet_turn_stream_padding(11));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_whole_messages_are_delivered);
    RUN_TEST(test_messages_split_at_every_byte);
    RUN_TEST(test_single_bytes_are_assembled);
    RUN_TEST(test_oversized_messages_are_skipped);
    RUN_TEST(test_other_content_is_malformed);
    RUN_TEST(test_padding);

    return UNITY_END();
}
