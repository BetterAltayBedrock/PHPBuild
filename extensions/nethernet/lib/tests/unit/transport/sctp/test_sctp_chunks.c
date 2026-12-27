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
 * @file test_sctp_chunks.c
 * @brief Tests for the SCTP chunk codecs.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_constants.h"
#include "transport/sctp/sctp_data_chunk.h"
#include "transport/sctp/sctp_forward_tsn_chunk.h"
#include "transport/sctp/sctp_init_chunk.h"
#include "transport/sctp/sctp_reconfig_chunk.h"
#include "transport/sctp/sctp_sack_chunk.h"
#include "transport/sctp/sctp_serial.h"
#include "unity.h"

static uint8_t buffer[NETHERNET_SCTP_PACKET_LIMIT];
static nethernet_sctp_packet_writer writer;
static nethernet_sctp_packet_reader reader;

void setUp(void)
{
    nethernet_sctp_packet_writer_begin(&writer, buffer, 42);
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static nethernet_sctp_chunk read_back(void)
{
    const size_t size = nethernet_sctp_packet_writer_finish(&writer);
    TEST_ASSERT_NOT_EQUAL(0, size);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_packet_reader_open(&reader, buffer, size));
    nethernet_sctp_chunk chunk;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_packet_reader_next(&reader, &chunk));

    return chunk;
}

static void test_serial_arithmetic_wraps(void)
{
    TEST_ASSERT_TRUE(nethernet_sctp_tsn_before(0xfffffff0u, 5));
    TEST_ASSERT_FALSE(nethernet_sctp_tsn_before(5, 0xfffffff0u));
    TEST_ASSERT_TRUE(nethernet_sctp_tsn_not_after(7, 7));
    TEST_ASSERT_TRUE(nethernet_sctp_ssn_before(65530, 3));
    TEST_ASSERT_FALSE(nethernet_sctp_ssn_before(3, 3));
}

static void test_data_round_trip(void)
{
    const nethernet_sctp_data_chunk data = {
        .flags = NETHERNET_SCTP_DATA_FLAG_BEGIN | NETHERNET_SCTP_DATA_FLAG_END,
        .tsn = 77,
        .stream = 3,
        .ssn = 9,
        .ppid = 53,
        .data = (const uint8_t *)"hello",
        .size = 5,
    };
    nethernet_sctp_data_chunk_write(&writer, &data);
    nethernet_sctp_chunk chunk = read_back();
    nethernet_sctp_data_chunk decoded;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_data_chunk_parse(&decoded, &chunk));
    TEST_ASSERT_EQUAL_UINT32(77, decoded.tsn);
    TEST_ASSERT_EQUAL_UINT16(3, decoded.stream);
    TEST_ASSERT_EQUAL_UINT16(9, decoded.ssn);
    TEST_ASSERT_EQUAL_UINT32(53, decoded.ppid);
    TEST_ASSERT_EQUAL_HEX8(3, decoded.flags);
    TEST_ASSERT_EQUAL_MEMORY("hello", decoded.data, 5);

    chunk.size = 12;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_sctp_data_chunk_parse(&decoded, &chunk));
}

static void test_init_round_trip_with_cookie_and_extensions(void)
{
    const nethernet_sctp_init_chunk init = {
        .initiate_tag = 0xabcdef01u,
        .receive_window = 131072,
        .outbound_streams = 1024,
        .inbound_streams = 2048,
        .initial_tsn = 555,
        .cookie = (const uint8_t *)"cookie!",
        .cookie_size = 7,
    };
    nethernet_sctp_init_chunk_write(&writer, NETHERNET_SCTP_CHUNK_INIT_ACK, &init);
    const nethernet_sctp_chunk chunk = read_back();
    TEST_ASSERT_EQUAL_UINT8(NETHERNET_SCTP_CHUNK_INIT_ACK, chunk.type);
    nethernet_sctp_init_chunk decoded;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_init_chunk_parse(&decoded, &chunk));
    TEST_ASSERT_EQUAL_HEX32(0xabcdef01u, decoded.initiate_tag);
    TEST_ASSERT_EQUAL_UINT32(131072, decoded.receive_window);
    TEST_ASSERT_EQUAL_UINT16(1024, decoded.outbound_streams);
    TEST_ASSERT_EQUAL_UINT16(2048, decoded.inbound_streams);
    TEST_ASSERT_EQUAL_UINT32(555, decoded.initial_tsn);
    TEST_ASSERT_TRUE(decoded.forward_tsn_supported);
    TEST_ASSERT_TRUE(decoded.reconfig_supported);
    TEST_ASSERT_EQUAL_size_t(7, decoded.cookie_size);
    TEST_ASSERT_EQUAL_MEMORY("cookie!", decoded.cookie, 7);
    TEST_ASSERT_EQUAL_size_t(0, decoded.unrecognized_count);
}

static void test_init_reports_unknown_parameters_by_their_type_bits(void)
{
    nethernet_sctp_packet_writer_begin_chunk(&writer, NETHERNET_SCTP_CHUNK_INIT, 0);
    nethernet_byte_writer *bytes = &writer.bytes;
    nethernet_byte_writer_u32be(bytes, 1);
    nethernet_byte_writer_u32be(bytes, 1000);
    nethernet_byte_writer_u16be(bytes, 1);
    nethernet_byte_writer_u16be(bytes, 1);
    nethernet_byte_writer_u32be(bytes, 9);

    for (size_t index = 0; index < 4; ++index) {
        static const uint16_t types[] = {0x8001, 0xc123, 0x4321, 0xc000};
        nethernet_byte_writer_u16be(bytes, types[index]);
        nethernet_byte_writer_u16be(bytes, 4);
    }

    nethernet_sctp_packet_writer_end_chunk(&writer);
    nethernet_sctp_chunk chunk = read_back();
    nethernet_sctp_init_chunk decoded;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_init_chunk_parse(&decoded, &chunk));
    TEST_ASSERT_EQUAL_size_t(2, decoded.unrecognized_count);
    TEST_ASSERT_EQUAL_HEX8(0xc1, decoded.unrecognized[0].data[0]);
    TEST_ASSERT_EQUAL_HEX8(0x43, decoded.unrecognized[1].data[0]);
    TEST_ASSERT_FALSE(decoded.forward_tsn_supported);

    chunk.value = (const uint8_t *)"\0\0\0\0\0\0\0\0\0\1\0\1\0\0\0\1";
    chunk.size = 16;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_sctp_init_chunk_parse(&decoded, &chunk));
}

static void test_sack_round_trip_and_validation(void)
{
    const nethernet_sctp_sack_chunk sack = {
        .cumulative_tsn = 100,
        .receive_window = 5000,
        .gap_count = 2,
        .gaps = {{.start = 2, .end = 3}, {.start = 6, .end = 6}},
        .duplicate_count = 1,
        .duplicates = {99},
    };
    nethernet_sctp_sack_chunk_write(&writer, &sack);
    nethernet_sctp_chunk chunk = read_back();
    nethernet_sctp_sack_chunk decoded;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_sack_chunk_parse(&decoded, &chunk));
    TEST_ASSERT_EQUAL_UINT32(100, decoded.cumulative_tsn);
    TEST_ASSERT_EQUAL_UINT32(5000, decoded.receive_window);
    TEST_ASSERT_EQUAL_size_t(2, decoded.gap_count);
    TEST_ASSERT_EQUAL_UINT16(6, decoded.gaps[1].start);
    TEST_ASSERT_EQUAL_size_t(1, decoded.duplicate_count);
    TEST_ASSERT_EQUAL_UINT32(99, decoded.duplicates[0]);

    chunk.size -= 4;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_sctp_sack_chunk_parse(&decoded, &chunk));
}

static void test_forward_tsn_round_trip(void)
{
    static nethernet_sctp_forward_tsn_chunk forward = {
        .new_cumulative_tsn = 900,
        .stream_count = 2,
        .streams = {{.stream = 1, .ssn = 4}, {.stream = 3, .ssn = 65535}},
    };
    nethernet_sctp_forward_tsn_chunk_write(&writer, &forward);
    nethernet_sctp_chunk chunk = read_back();
    static nethernet_sctp_forward_tsn_chunk decoded;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_forward_tsn_chunk_parse(&decoded, &chunk));
    TEST_ASSERT_EQUAL_UINT32(900, decoded.new_cumulative_tsn);
    TEST_ASSERT_EQUAL_size_t(2, decoded.stream_count);
    TEST_ASSERT_EQUAL_UINT16(3, decoded.streams[1].stream);
    TEST_ASSERT_EQUAL_UINT16(65535, decoded.streams[1].ssn);

    chunk.size = 6;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_sctp_forward_tsn_chunk_parse(&decoded, &chunk));
}

static void test_reconfig_round_trip(void)
{
    const uint16_t streams[] = {1, 3, 5};
    const nethernet_sctp_reset_request request = {
        .sequence = 10,
        .last_response = 20,
        .last_tsn = 30,
        .streams = streams,
        .stream_count = 3,
    };
    const nethernet_sctp_reconfig_response response = {.sequence = 19, .result = NETHERNET_SCTP_RECONFIG_PERFORMED};
    nethernet_sctp_reconfig_chunk_write(&writer, &response, &request);
    nethernet_sctp_chunk chunk = read_back();
    nethernet_sctp_reconfig_parameter parameters[NETHERNET_SCTP_RECONFIG_PARAMETER_LIMIT];
    size_t count = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_reconfig_chunk_parse(&chunk, parameters, &count));
    TEST_ASSERT_EQUAL_size_t(2, count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_RECONFIG_OUTGOING_RESET, parameters[0].kind);
    TEST_ASSERT_EQUAL_UINT32(10, parameters[0].sequence);
    TEST_ASSERT_EQUAL_UINT32(30, parameters[0].last_tsn);
    TEST_ASSERT_EQUAL_size_t(3, parameters[0].stream_count);
    TEST_ASSERT_EQUAL_HEX8(5, parameters[0].streams[5]);
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_RECONFIG_RESPONSE, parameters[1].kind);
    TEST_ASSERT_EQUAL_UINT32(19, parameters[1].sequence);
    TEST_ASSERT_EQUAL_UINT32(NETHERNET_SCTP_RECONFIG_PERFORMED, parameters[1].result);

    const uint8_t unknown[] = {0, 99, 0, 8, 0, 0, 0, 1};
    chunk.value = unknown;
    chunk.size = sizeof(unknown);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_sctp_reconfig_chunk_parse(&chunk, parameters, &count));
    const uint8_t add_streams[] = {0, 17, 0, 12, 0, 0, 0, 7, 0, 1, 0, 0};
    chunk.value = add_streams;
    chunk.size = sizeof(add_streams);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_reconfig_chunk_parse(&chunk, parameters, &count));
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_RECONFIG_UNSUPPORTED_REQUEST, parameters[0].kind);
    TEST_ASSERT_EQUAL_UINT32(7, parameters[0].sequence);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_serial_arithmetic_wraps);
    RUN_TEST(test_data_round_trip);
    RUN_TEST(test_init_round_trip_with_cookie_and_extensions);
    RUN_TEST(test_init_reports_unknown_parameters_by_their_type_bits);
    RUN_TEST(test_sack_round_trip_and_validation);
    RUN_TEST(test_forward_tsn_round_trip);
    RUN_TEST(test_reconfig_round_trip);

    return UNITY_END();
}
