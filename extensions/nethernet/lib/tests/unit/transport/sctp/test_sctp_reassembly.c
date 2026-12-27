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
 * @file test_sctp_reassembly.c
 * @brief Tests for SCTP message reassembly and ordered delivery.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "transport/sctp/sctp_constants.h"
#include "transport/sctp/sctp_reassembly.h"
#include "counting_allocator.h"
#include "unity.h"

enum { message_capacity = 16 };

typedef struct delivered_message {
    uint16_t stream;
    uint32_t ppid;
    char text[64];
} delivered_message;

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_sctp_reassembly reassembly;
static delivered_message messages[message_capacity];
static size_t message_count;

static void collect(void *context, const uint16_t stream, const uint32_t ppid, const uint8_t *data, const size_t size)
{
    (void)context;
    TEST_ASSERT_LESS_THAN_size_t(message_capacity, message_count);
    delivered_message *message = &messages[message_count++];
    message->stream = stream;
    message->ppid = ppid;
    memcpy(message->text, data, size);
    message->text[size] = '\0';
}

void setUp(void)
{
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    message_count = 0;
    nethernet_sctp_reassembly_init(&reassembly, &allocator, collect, NULL);
}

void tearDown(void)
{
    nethernet_sctp_reassembly_release(&reassembly);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static nethernet_status insert(const uint32_t tsn, const uint16_t stream, const uint16_t ssn, const unsigned flags,
                               const char *text)
{
    const nethernet_sctp_data_chunk chunk = {
        .flags = (uint8_t)flags,
        .tsn = tsn,
        .stream = stream,
        .ssn = ssn,
        .ppid = 51,
        .data = (const uint8_t *)text,
        .size = strlen(text),
    };

    return nethernet_sctp_reassembly_insert(&reassembly, &chunk);
}

static const unsigned whole = NETHERNET_SCTP_DATA_FLAG_BEGIN | NETHERNET_SCTP_DATA_FLAG_END;
static const unsigned begin = NETHERNET_SCTP_DATA_FLAG_BEGIN;
static const unsigned middle = 0;
static const unsigned end = NETHERNET_SCTP_DATA_FLAG_END;
static const unsigned unordered = NETHERNET_SCTP_DATA_FLAG_UNORDERED;

static void test_ordered_messages_wait_for_their_turn(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(2, 1, 1, whole, "second"));
    TEST_ASSERT_EQUAL_size_t(0, message_count);
    TEST_ASSERT_EQUAL_size_t(nethernet_sctp_reassembly_cost(6), reassembly.buffered_bytes);
    TEST_ASSERT_EQUAL_size_t(1, reassembly.fragment_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(1, 1, 0, whole, "first"));
    TEST_ASSERT_EQUAL_size_t(2, message_count);
    TEST_ASSERT_EQUAL_STRING("first", messages[0].text);
    TEST_ASSERT_EQUAL_STRING("second", messages[1].text);
    TEST_ASSERT_EQUAL_UINT32(51, messages[1].ppid);
    TEST_ASSERT_EQUAL_size_t(0, reassembly.buffered_bytes);
    TEST_ASSERT_EQUAL_size_t(0, reassembly.fragment_count);
}

static void test_fragments_join_in_tsn_order(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(12, 4, 0, end, "ld"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(10, 4, 0, begin, "hel"));
    TEST_ASSERT_EQUAL_size_t(0, message_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(11, 4, 0, middle, "lo wor"));
    TEST_ASSERT_EQUAL_size_t(1, message_count);
    TEST_ASSERT_EQUAL_STRING("hello world", messages[0].text);
    TEST_ASSERT_EQUAL_UINT16(4, messages[0].stream);
}

static void test_unordered_messages_skip_the_queue(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(5, 2, 3, whole, "late"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(7, 2, 0, unordered | end, "b"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(6, 2, 0, unordered | begin, "a"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(8, 2, 0, unordered | whole, "c"));
    TEST_ASSERT_EQUAL_size_t(2, message_count);
    TEST_ASSERT_EQUAL_STRING("ab", messages[0].text);
    TEST_ASSERT_EQUAL_STRING("c", messages[1].text);
}

static void test_forward_tsn_drops_abandoned_messages_and_releases_waiting_ones(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(20, 0, 0, unordered | begin, "lost"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(22, 1, 0, begin, "par"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(25, 1, 2, whole, "kept"));
    static nethernet_sctp_forward_tsn_chunk forward = {
        .new_cumulative_tsn = 24,
        .stream_count = 1,
        .streams = {{.stream = 1, .ssn = 1}},
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_reassembly_skip(&reassembly, &forward));
    TEST_ASSERT_EQUAL_size_t(1, message_count);
    TEST_ASSERT_EQUAL_STRING("kept", messages[0].text);
    TEST_ASSERT_EQUAL_size_t(0, reassembly.buffered_bytes);
    TEST_ASSERT_EQUAL_size_t(0, reassembly.fragment_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(26, 1, 3, whole, "next"));
    TEST_ASSERT_EQUAL_size_t(2, message_count);
}

static void test_stream_reset_restarts_sequence_numbers(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(1, 6, 0, whole, "x"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(2, 6, 1, whole, "y"));
    nethernet_sctp_reassembly_reset_stream(&reassembly, 6);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(3, 6, 0, whole, "z"));
    TEST_ASSERT_EQUAL_size_t(3, message_count);
}

static void test_allocation_failures_are_reported(void)
{
    counter.allowed = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY, insert(1, 0, 0, begin, "a"));
    counter.allowed = 2;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(1, 0, 0, unordered | begin, "a"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY, insert(2, 0, 0, unordered | end, "b"));
    TEST_ASSERT_EQUAL_size_t(0, message_count);
}

static void test_waiting_messages_are_delivered_in_stream_order(void)
{
    static const char *const texts[] = {"0", "1", "2", "3", "4"};

    for (uint32_t index = 4; index > 0; --index) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(10 + index, 1, (uint16_t)index, whole, texts[index]));
    }

    TEST_ASSERT_EQUAL_size_t(0, message_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(10, 1, 0, whole, texts[0]));
    TEST_ASSERT_EQUAL_size_t(5, message_count);

    for (size_t index = 0; index < 5; ++index) {
        TEST_ASSERT_EQUAL_STRING(texts[index], messages[index].text);
    }

    TEST_ASSERT_EQUAL_size_t(0, reassembly.buffered_bytes);
    TEST_ASSERT_EQUAL_size_t(0, reassembly.fragment_count);
}

static void test_message_after_an_incomplete_one_follows_it(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(1, 1, 0, begin, "a"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(4, 1, 1, begin, "d"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(5, 1, 1, end, "e"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(3, 1, 0, end, "c"));
    TEST_ASSERT_EQUAL_size_t(0, message_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(2, 1, 0, middle, "b"));
    TEST_ASSERT_EQUAL_size_t(2, message_count);
    TEST_ASSERT_EQUAL_STRING("abc", messages[0].text);
    TEST_ASSERT_EQUAL_STRING("de", messages[1].text);
    TEST_ASSERT_EQUAL_size_t(0, reassembly.fragment_count);
}

static void test_streams_do_not_wait_for_each_other(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(2, 1, 1, whole, "one-1"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(4, 2, 1, whole, "two-1"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(5, 1, 2, begin, "one"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(3, 2, 0, whole, "two-0"));
    TEST_ASSERT_EQUAL_size_t(2, message_count);
    TEST_ASSERT_EQUAL_STRING("two-0", messages[0].text);
    TEST_ASSERT_EQUAL_STRING("two-1", messages[1].text);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(6, 1, 2, end, "-2"));
    TEST_ASSERT_EQUAL_size_t(2, message_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(1, 1, 0, whole, "one-0"));
    TEST_ASSERT_EQUAL_size_t(5, message_count);
    TEST_ASSERT_EQUAL_STRING("one-0", messages[2].text);
    TEST_ASSERT_EQUAL_STRING("one-1", messages[3].text);
    TEST_ASSERT_EQUAL_STRING("one-2", messages[4].text);
    TEST_ASSERT_EQUAL_size_t(0, reassembly.fragment_count);
}

static void test_message_after_a_skipped_half_is_delivered(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(1, 1, 0, begin, "half"));
    static nethernet_sctp_forward_tsn_chunk forward = {
        .new_cumulative_tsn = 2,
        .stream_count = 1,
        .streams = {{.stream = 1, .ssn = 0}},
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_reassembly_skip(&reassembly, &forward));
    TEST_ASSERT_EQUAL_size_t(0, reassembly.fragment_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(3, 1, 1, begin, "ne"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(4, 1, 1, end, "xt"));
    TEST_ASSERT_EQUAL_size_t(1, message_count);
    TEST_ASSERT_EQUAL_STRING("next", messages[0].text);
}

static void test_fragments_of_different_messages_are_not_joined(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(1, 1, 0, begin, "a"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(2, 1, 1, end, "b"));
    TEST_ASSERT_EQUAL_size_t(0, message_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(3, 1, 0, end, "c"));
    TEST_ASSERT_EQUAL_size_t(0, message_count);
}

static void test_forward_tsn_releases_every_stream_it_names(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(3, 1, 1, begin, "one"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(4, 1, 1, end, "-1"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(5, 2, 1, whole, "two-1"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(6, 3, 1, whole, "three-1"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, insert(7, 1, 2, whole, "one-2"));
    static nethernet_sctp_forward_tsn_chunk forward = {
        .new_cumulative_tsn = 2,
        .stream_count = 2,
        .streams = {{.stream = 2, .ssn = 0}, {.stream = 1, .ssn = 0}},
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_reassembly_skip(&reassembly, &forward));
    TEST_ASSERT_EQUAL_size_t(3, message_count);
    TEST_ASSERT_EQUAL_STRING("one-1", messages[0].text);
    TEST_ASSERT_EQUAL_STRING("two-1", messages[1].text);
    TEST_ASSERT_EQUAL_STRING("one-2", messages[2].text);
    TEST_ASSERT_EQUAL_size_t(1, reassembly.fragment_count);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_ordered_messages_wait_for_their_turn);
    RUN_TEST(test_fragments_join_in_tsn_order);
    RUN_TEST(test_unordered_messages_skip_the_queue);
    RUN_TEST(test_forward_tsn_drops_abandoned_messages_and_releases_waiting_ones);
    RUN_TEST(test_stream_reset_restarts_sequence_numbers);
    RUN_TEST(test_allocation_failures_are_reported);
    RUN_TEST(test_waiting_messages_are_delivered_in_stream_order);
    RUN_TEST(test_message_after_an_incomplete_one_follows_it);
    RUN_TEST(test_streams_do_not_wait_for_each_other);
    RUN_TEST(test_message_after_a_skipped_half_is_delivered);
    RUN_TEST(test_fragments_of_different_messages_are_not_joined);
    RUN_TEST(test_forward_tsn_releases_every_stream_it_names);

    return UNITY_END();
}
