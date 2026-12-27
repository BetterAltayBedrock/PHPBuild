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
 * @file test_sctp_outbound_queue.c
 * @brief Tests for the SCTP outbound queue.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_constants.h"
#include "transport/sctp/sctp_outbound_queue.h"
#include "counting_allocator.h"
#include "unity.h"

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_sctp_outbound_queue queue;

void setUp(void)
{
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    nethernet_sctp_outbound_queue_init(&queue, &allocator, 1000, 4096);
}

void tearDown(void)
{
    nethernet_sctp_outbound_queue_release(&queue);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static nethernet_status enqueue_expiring(const uint16_t stream, const bool unordered, const uint16_t retransmissions,
                                         const size_t size, const uint64_t expires_ms)
{
    static uint8_t payload[8192];
    nethernet_sctp_payload_part part = {.data = payload, .size = size};
    const nethernet_sctp_outbound_message message = {
        .stream = stream,
        .ppid = 53,
        .unordered = unordered,
        .max_retransmissions = retransmissions,
        .expires_ms = expires_ms,
        .parts = &part,
        .part_count = 1,
        .size = size,
    };

    return nethernet_sctp_outbound_queue_enqueue(&queue, &message, 100);
}

static nethernet_status enqueue(const uint16_t stream, const bool unordered, const uint16_t retransmissions,
                                const size_t size)
{
    return enqueue_expiring(stream, unordered, retransmissions, size, NETHERNET_SCTP_NO_EXPIRY);
}

static size_t send_all(const uint64_t now_ms)
{
    size_t sent = 0;
    nethernet_sctp_outbound_chunk *chunk;

    while ((chunk = nethernet_sctp_outbound_queue_next_retransmission(&queue)) != NULL ||
           (chunk = nethernet_sctp_outbound_queue_next_pending(&queue)) != NULL) {
        nethernet_sctp_outbound_queue_mark_sent(&queue, chunk, now_ms);
        ++sent;
    }

    return sent;
}

static nethernet_sctp_sack_chunk sack_of(const uint32_t cumulative, const uint16_t gap_start, const uint16_t gap_end)
{
    nethernet_sctp_sack_chunk sack = {.cumulative_tsn = cumulative, .receive_window = 65536};

    if (gap_start != 0) {
        sack.gaps[0] = (nethernet_sctp_gap_block){.start = gap_start, .end = gap_end};
        sack.gap_count = 1;
    }

    return sack;
}

static void test_messages_are_fragmented_with_consecutive_tsns(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, enqueue(1, false, NETHERNET_SCTP_UNLIMITED_RETRANSMISSIONS, 250));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, enqueue(1, false, NETHERNET_SCTP_UNLIMITED_RETRANSMISSIONS, 10));
    TEST_ASSERT_EQUAL_size_t(260, queue.buffered_bytes);
    const nethernet_sctp_outbound_chunk *chunk = queue.head;
    TEST_ASSERT_EQUAL_UINT32(1000, chunk->tsn);
    TEST_ASSERT_EQUAL_HEX8(NETHERNET_SCTP_DATA_FLAG_BEGIN, chunk->flags);
    TEST_ASSERT_EQUAL_HEX8(0, chunk->next->flags);
    TEST_ASSERT_EQUAL_HEX8(NETHERNET_SCTP_DATA_FLAG_END, chunk->next->next->flags);
    TEST_ASSERT_EQUAL_size_t(50, chunk->next->next->size);
    TEST_ASSERT_EQUAL_UINT16(1, queue.tail->ssn);
    TEST_ASSERT_EQUAL_UINT32(1003, nethernet_sctp_outbound_queue_last_tsn(&queue));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_WOULD_BLOCK, enqueue(1, false, 0, 4000));
}

static void test_acknowledgements_release_chunks_and_measure_rtt(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, enqueue(0, false, NETHERNET_SCTP_UNLIMITED_RETRANSMISSIONS, 300));
    TEST_ASSERT_EQUAL_size_t(3, send_all(10));
    TEST_ASSERT_EQUAL_size_t(300, queue.flight_bytes);
    TEST_ASSERT_TRUE(nethernet_sctp_outbound_queue_has_outstanding(&queue));
    TEST_ASSERT_EQUAL_UINT32(1002, nethernet_sctp_outbound_queue_highest_sent(&queue));

    nethernet_sctp_ack_result result;
    nethernet_sctp_sack_chunk sack = sack_of(1000, 2, 2);
    TEST_ASSERT_TRUE(nethernet_sctp_outbound_queue_acknowledge(&queue, &sack, 60, &result));
    TEST_ASSERT_EQUAL_size_t(200, result.acked_bytes);
    TEST_ASSERT_EQUAL_UINT64(50, result.rtt_ms);
    TEST_ASSERT_TRUE(result.cumulative_advanced);
    TEST_ASSERT_EQUAL_size_t(100, queue.flight_bytes);
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_CHUNK_GAP_ACKED, queue.tail->state);

    sack = sack_of(999, 0, 0);
    TEST_ASSERT_FALSE(nethernet_sctp_outbound_queue_acknowledge(&queue, &sack, 70, &result));
    sack = sack_of(1002, 0, 0);
    TEST_ASSERT_TRUE(nethernet_sctp_outbound_queue_acknowledge(&queue, &sack, 70, &result));
    TEST_ASSERT_EQUAL_size_t(100, result.acked_bytes);
    TEST_ASSERT_EQUAL_size_t(0, queue.buffered_bytes);
    TEST_ASSERT_FALSE(nethernet_sctp_outbound_queue_has_outstanding(&queue));
}

static void test_three_miss_indications_trigger_fast_retransmit(void)
{
    for (int index = 0; index < 5; ++index) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, enqueue(0, false, NETHERNET_SCTP_UNLIMITED_RETRANSMISSIONS, 10));
    }

    send_all(0);
    nethernet_sctp_ack_result result = {0};

    for (uint16_t end = 2; end <= 4; ++end) {
        nethernet_sctp_sack_chunk sack = sack_of(999, 2, end);
        nethernet_sctp_outbound_queue_acknowledge(&queue, &sack, 5, &result);
    }

    TEST_ASSERT_TRUE(result.fast_retransmit);
    nethernet_sctp_outbound_chunk *chunk = nethernet_sctp_outbound_queue_next_retransmission(&queue);
    TEST_ASSERT_NOT_NULL(chunk);
    TEST_ASSERT_EQUAL_UINT32(1000, chunk->tsn);
    nethernet_sctp_outbound_queue_mark_sent(&queue, chunk, 6);
    TEST_ASSERT_NULL(nethernet_sctp_outbound_queue_next_retransmission(&queue));
}

static void test_retransmission_limit_abandons_the_message_and_forwards_the_tsn(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, enqueue(2, false, 0, 150));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, enqueue(3, true, 0, 10));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, enqueue(4, false, NETHERNET_SCTP_UNLIMITED_RETRANSMISSIONS, 10));
    send_all(0);
    nethernet_sctp_outbound_queue_retransmit_all(&queue);
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_CHUNK_ABANDONED, queue.head->state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_CHUNK_ABANDONED, queue.head->next->next->state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_CHUNK_RETRANSMIT, queue.tail->state);
    TEST_ASSERT_EQUAL_size_t(0, queue.flight_bytes);

    static nethernet_sctp_forward_tsn_chunk forward;
    TEST_ASSERT_TRUE(nethernet_sctp_outbound_queue_forward_tsn(&queue, &forward));
    TEST_ASSERT_EQUAL_UINT32(1002, forward.new_cumulative_tsn);
    TEST_ASSERT_EQUAL_size_t(1, forward.stream_count);
    TEST_ASSERT_EQUAL_UINT16(2, forward.streams[0].stream);
    TEST_ASSERT_EQUAL_UINT16(0, forward.streams[0].ssn);

    nethernet_sctp_ack_result result;
    const nethernet_sctp_sack_chunk sack = sack_of(1002, 0, 0);
    TEST_ASSERT_TRUE(nethernet_sctp_outbound_queue_acknowledge(&queue, &sack, 1, &result));
    TEST_ASSERT_EQUAL_size_t(0, result.acked_bytes);
    TEST_ASSERT_FALSE(nethernet_sctp_outbound_queue_forward_tsn(&queue, &forward));
    TEST_ASSERT_EQUAL_size_t(10, queue.buffered_bytes);
}

static void test_empty_messages_are_refused(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          enqueue(1, false, NETHERNET_SCTP_UNLIMITED_RETRANSMISSIONS, 0));
    TEST_ASSERT_NULL(nethernet_sctp_outbound_queue_next_pending(&queue));
    TEST_ASSERT_EQUAL_size_t(0, queue.buffered_bytes);
}

static void test_expired_unsent_messages_are_forwarded(void)
{
    static uint8_t payload[10];
    nethernet_sctp_payload_part part = {.data = payload, .size = 10};
    const nethernet_sctp_outbound_message message = {
        .stream = 5,
        .ppid = 51,
        .unordered = true,
        .max_retransmissions = NETHERNET_SCTP_UNLIMITED_RETRANSMISSIONS,
        .expires_ms = 100,
        .parts = &part,
        .part_count = 1,
        .size = 10,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_outbound_queue_enqueue(&queue, &message, 100));
    nethernet_sctp_outbound_queue_expire(&queue, 99);
    TEST_ASSERT_NOT_NULL(nethernet_sctp_outbound_queue_next_pending(&queue));
    nethernet_sctp_outbound_queue_expire(&queue, 100);
    TEST_ASSERT_NULL(nethernet_sctp_outbound_queue_next_pending(&queue));
    TEST_ASSERT_TRUE(nethernet_sctp_outbound_queue_has_outstanding(&queue));
    static nethernet_sctp_forward_tsn_chunk forward;
    TEST_ASSERT_TRUE(nethernet_sctp_outbound_queue_forward_tsn(&queue, &forward));
    TEST_ASSERT_EQUAL_UINT32(1000, forward.new_cumulative_tsn);
    TEST_ASSERT_EQUAL_size_t(0, forward.stream_count);
}

static void test_reneged_gap_acks_are_recovered_by_timeout(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, enqueue(0, false, NETHERNET_SCTP_UNLIMITED_RETRANSMISSIONS, 200));
    send_all(0);
    nethernet_sctp_ack_result result;
    const nethernet_sctp_sack_chunk sack = sack_of(999, 1, 2);
    nethernet_sctp_outbound_queue_acknowledge(&queue, &sack, 1, &result);
    TEST_ASSERT_EQUAL_size_t(0, queue.flight_bytes);
    nethernet_sctp_outbound_queue_retransmit_all(&queue);
    const nethernet_sctp_outbound_chunk *chunk = nethernet_sctp_outbound_queue_next_retransmission(&queue);
    TEST_ASSERT_NOT_NULL(chunk);
    TEST_ASSERT_EQUAL_UINT32(1000, chunk->tsn);
}

static void test_gathered_parts_are_joined_across_fragments(void)
{
    nethernet_sctp_payload_part parts[] = {
        {.data = "a", .size = 1},
        {.data = NULL, .size = 0},
        {.data = "bcdefghijklmnopqrstuvwxyz", .size = 25},
    };
    const nethernet_sctp_outbound_message message = {
        .stream = 0,
        .ppid = 53,
        .unordered = false,
        .max_retransmissions = NETHERNET_SCTP_UNLIMITED_RETRANSMISSIONS,
        .expires_ms = NETHERNET_SCTP_NO_EXPIRY,
        .parts = parts,
        .part_count = 3,
        .size = 26,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_outbound_queue_enqueue(&queue, &message, 10));
    TEST_ASSERT_EQUAL_MEMORY("abcdefghij", queue.head->data, 10);
    TEST_ASSERT_EQUAL_MEMORY("klmnopqrst", queue.head->next->data, 10);
    TEST_ASSERT_EQUAL_MEMORY("uvwxyz", queue.tail->data, 6);
}

static void test_allocation_failure_leaves_the_queue_unchanged(void)
{
    counter.allowed = 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY, enqueue(0, false, 0, 250));
    TEST_ASSERT_NULL(queue.head);
    TEST_ASSERT_EQUAL_size_t(0, queue.buffered_bytes);
    TEST_ASSERT_EQUAL_UINT32(1000, queue.next_tsn);
}

static void test_expiring_chunks_are_counted_until_they_end(void)
{
    const uint16_t unlimited = NETHERNET_SCTP_UNLIMITED_RETRANSMISSIONS;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, enqueue(0, false, unlimited, 200));
    TEST_ASSERT_EQUAL_size_t(0, queue.expiring_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, enqueue_expiring(1, false, unlimited, 200, 100));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, enqueue(0, false, unlimited, 100));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, enqueue_expiring(1, false, unlimited, 100, 500));
    TEST_ASSERT_EQUAL_size_t(3, queue.expiring_count);
    counter.allowed = 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY, enqueue_expiring(1, false, unlimited, 200, 500));
    counter.allowed = SIZE_MAX;
    TEST_ASSERT_EQUAL_size_t(3, queue.expiring_count);

    send_all(0);
    nethernet_sctp_outbound_queue_expire(&queue, 100);
    TEST_ASSERT_EQUAL_size_t(1, queue.expiring_count);
    nethernet_sctp_outbound_queue_expire(&queue, 200);
    TEST_ASSERT_EQUAL_size_t(1, queue.expiring_count);

    nethernet_sctp_ack_result result;
    const nethernet_sctp_sack_chunk sack = sack_of(1005, 0, 0);
    TEST_ASSERT_TRUE(nethernet_sctp_outbound_queue_acknowledge(&queue, &sack, 200, &result));
    TEST_ASSERT_NULL(queue.head);
    TEST_ASSERT_EQUAL_size_t(0, queue.expiring_count);
}

static void test_acknowledgement_of_unsent_chunks_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, enqueue(0, false, NETHERNET_SCTP_UNLIMITED_RETRANSMISSIONS, 300));
    nethernet_sctp_outbound_queue_mark_sent(&queue, nethernet_sctp_outbound_queue_next_pending(&queue), 0);

    nethernet_sctp_ack_result result;
    nethernet_sctp_sack_chunk sack = sack_of(1002, 0, 0);
    TEST_ASSERT_FALSE(nethernet_sctp_outbound_queue_acknowledge(&queue, &sack, 5, &result));
    TEST_ASSERT_EQUAL_UINT32(999, queue.cumulative_ack);

    sack = sack_of(1000, 0, 0);
    TEST_ASSERT_TRUE(nethernet_sctp_outbound_queue_acknowledge(&queue, &sack, 5, &result));
    TEST_ASSERT_EQUAL_size_t(100, result.acked_bytes);
    TEST_ASSERT_EQUAL_size_t(2, send_all(6));
    sack = sack_of(1002, 0, 0);
    TEST_ASSERT_TRUE(nethernet_sctp_outbound_queue_acknowledge(&queue, &sack, 7, &result));
    TEST_ASSERT_NULL(queue.head);
}

static void test_expired_message_behind_a_pending_one_is_acknowledged(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, enqueue(0, false, NETHERNET_SCTP_UNLIMITED_RETRANSMISSIONS, 10));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          enqueue_expiring(1, false, NETHERNET_SCTP_UNLIMITED_RETRANSMISSIONS, 10, 100));
    nethernet_sctp_outbound_queue_expire(&queue, 100);
    TEST_ASSERT_EQUAL_size_t(1, send_all(100));

    nethernet_sctp_ack_result result;
    nethernet_sctp_sack_chunk sack = sack_of(1000, 0, 0);
    TEST_ASSERT_TRUE(nethernet_sctp_outbound_queue_acknowledge(&queue, &sack, 110, &result));
    static nethernet_sctp_forward_tsn_chunk forward;
    TEST_ASSERT_TRUE(nethernet_sctp_outbound_queue_forward_tsn(&queue, &forward));
    TEST_ASSERT_EQUAL_UINT32(1001, forward.new_cumulative_tsn);
    TEST_ASSERT_TRUE(nethernet_sctp_outbound_queue_has_outstanding(&queue));

    sack = sack_of(1001, 0, 0);
    TEST_ASSERT_TRUE(nethernet_sctp_outbound_queue_acknowledge(&queue, &sack, 120, &result));
    TEST_ASSERT_NULL(queue.head);
    TEST_ASSERT_EQUAL_size_t(0, queue.buffered_bytes);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_messages_are_fragmented_with_consecutive_tsns);
    RUN_TEST(test_acknowledgements_release_chunks_and_measure_rtt);
    RUN_TEST(test_three_miss_indications_trigger_fast_retransmit);
    RUN_TEST(test_retransmission_limit_abandons_the_message_and_forwards_the_tsn);
    RUN_TEST(test_expired_unsent_messages_are_forwarded);
    RUN_TEST(test_reneged_gap_acks_are_recovered_by_timeout);
    RUN_TEST(test_gathered_parts_are_joined_across_fragments);
    RUN_TEST(test_allocation_failure_leaves_the_queue_unchanged);
    RUN_TEST(test_empty_messages_are_refused);
    RUN_TEST(test_expiring_chunks_are_counted_until_they_end);
    RUN_TEST(test_acknowledgement_of_unsent_chunks_is_refused);
    RUN_TEST(test_expired_message_behind_a_pending_one_is_acknowledged);

    return UNITY_END();
}
