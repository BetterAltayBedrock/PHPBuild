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
 * @file test_sctp_receive_tracker.c
 * @brief Tests for the SCTP receive tracker and stream table.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_receive_tracker.h"
#include "transport/sctp/sctp_stream_table.h"
#include "counting_allocator.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_in_order_tsns_advance_the_cumulative_tsn(void)
{
    nethernet_sctp_receive_tracker tracker;
    nethernet_sctp_receive_tracker_init(&tracker, 0);
    TEST_ASSERT_EQUAL_UINT32(0xffffffffu, tracker.cumulative_tsn);
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_TSN_NEW, nethernet_sctp_receive_tracker_classify(&tracker, 0));
    nethernet_sctp_receive_tracker_record(&tracker, 0);
    nethernet_sctp_receive_tracker_record(&tracker, 1);
    TEST_ASSERT_EQUAL_UINT32(1, tracker.cumulative_tsn);
    TEST_ASSERT_FALSE(nethernet_sctp_receive_tracker_has_gaps(&tracker));
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_TSN_DUPLICATE, nethernet_sctp_receive_tracker_classify(&tracker, 1));
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_TSN_OUTSIDE_WINDOW,
                          nethernet_sctp_receive_tracker_classify(&tracker, 1 + NETHERNET_SCTP_RECEIVE_WINDOW_TSNS));
}

static void test_gaps_and_duplicates_are_reported(void)
{
    nethernet_sctp_receive_tracker tracker;
    nethernet_sctp_receive_tracker_init(&tracker, 100);

    for (size_t index = 0; index < 4; ++index) {
        static const uint32_t tsns[] = {100, 102, 103, 106};
        nethernet_sctp_receive_tracker_record(&tracker, tsns[index]);
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_TSN_DUPLICATE, nethernet_sctp_receive_tracker_classify(&tracker, 103));
    nethernet_sctp_receive_tracker_note_duplicate(&tracker, 103);
    TEST_ASSERT_TRUE(nethernet_sctp_receive_tracker_has_gaps(&tracker));
    nethernet_sctp_sack_chunk sack;
    nethernet_sctp_receive_tracker_fill_sack(&tracker, &sack);
    TEST_ASSERT_EQUAL_UINT32(100, sack.cumulative_tsn);
    TEST_ASSERT_EQUAL_size_t(2, sack.gap_count);
    TEST_ASSERT_EQUAL_UINT16(2, sack.gaps[0].start);
    TEST_ASSERT_EQUAL_UINT16(3, sack.gaps[0].end);
    TEST_ASSERT_EQUAL_UINT16(6, sack.gaps[1].start);
    TEST_ASSERT_EQUAL_UINT16(6, sack.gaps[1].end);
    TEST_ASSERT_EQUAL_size_t(1, sack.duplicate_count);
    TEST_ASSERT_EQUAL_size_t(0, tracker.duplicate_count);

    nethernet_sctp_receive_tracker_record(&tracker, 101);
    TEST_ASSERT_EQUAL_UINT32(103, tracker.cumulative_tsn);
    nethernet_sctp_receive_tracker_forward(&tracker, 105);
    TEST_ASSERT_EQUAL_UINT32(106, tracker.cumulative_tsn);
    TEST_ASSERT_FALSE(nethernet_sctp_receive_tracker_has_gaps(&tracker));
    nethernet_sctp_receive_tracker_forward(&tracker, 50);
    TEST_ASSERT_EQUAL_UINT32(106, tracker.cumulative_tsn);
    nethernet_sctp_receive_tracker_forward(&tracker, 106 + (3 * NETHERNET_SCTP_RECEIVE_WINDOW_TSNS));
    TEST_ASSERT_EQUAL_UINT32(106 + (3 * NETHERNET_SCTP_RECEIVE_WINDOW_TSNS), tracker.cumulative_tsn);
}

static void test_tracker_wraps_around_zero(void)
{
    nethernet_sctp_receive_tracker tracker;
    nethernet_sctp_receive_tracker_init(&tracker, 0xfffffffeu);
    nethernet_sctp_receive_tracker_record(&tracker, 0xfffffffeu);
    nethernet_sctp_receive_tracker_record(&tracker, 1);
    nethernet_sctp_sack_chunk sack;
    nethernet_sctp_receive_tracker_fill_sack(&tracker, &sack);
    TEST_ASSERT_EQUAL_UINT32(0xfffffffeu, sack.cumulative_tsn);
    TEST_ASSERT_EQUAL_size_t(1, sack.gap_count);
    TEST_ASSERT_EQUAL_UINT16(3, sack.gaps[0].start);
    nethernet_sctp_receive_tracker_record(&tracker, 0xffffffffu);
    nethernet_sctp_receive_tracker_record(&tracker, 0);
    TEST_ASSERT_EQUAL_UINT32(1, tracker.cumulative_tsn);
}

static void test_stream_table_tracks_sparse_streams(void)
{
    counting_allocator counter;
    counting_allocator_reset(&counter);
    const nethernet_allocator allocator = counting_allocator_interface(&counter);
    nethernet_sctp_stream_table table;
    nethernet_sctp_stream_table_init(&table, &allocator);
    TEST_ASSERT_EQUAL_UINT16(0, nethernet_sctp_stream_table_get(&table, 9));

    for (uint16_t stream = 0; stream < 10; ++stream) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_sctp_stream_table_set(&table, stream, (uint16_t)(stream + 1)));
    }

    TEST_ASSERT_EQUAL_UINT16(10, nethernet_sctp_stream_table_get(&table, 9));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_stream_table_set(&table, 3, 0));
    TEST_ASSERT_EQUAL_UINT16(0, nethernet_sctp_stream_table_get(&table, 3));
    TEST_ASSERT_EQUAL_UINT16(10, nethernet_sctp_stream_table_get(&table, 9));
    TEST_ASSERT_EQUAL_size_t(9, table.count);
    nethernet_sctp_stream_table_release(&table);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);
    TEST_ASSERT_FALSE(counter.size_mismatch);

    counter.allowed = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY, nethernet_sctp_stream_table_set(&table, 1, 1));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_in_order_tsns_advance_the_cumulative_tsn);
    RUN_TEST(test_gaps_and_duplicates_are_reported);
    RUN_TEST(test_tracker_wraps_around_zero);
    RUN_TEST(test_stream_table_tracks_sparse_streams);

    return UNITY_END();
}
