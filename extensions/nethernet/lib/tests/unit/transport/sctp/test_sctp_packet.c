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
 * @file test_sctp_packet.c
 * @brief Tests for SCTP packet writing and reading.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "core/encoding/crc32c.h"
#include "transport/sctp/sctp_constants.h"
#include "transport/sctp/sctp_packet_reader.h"
#include "transport/sctp/sctp_packet_writer.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static size_t build_sample(uint8_t *buffer)
{
    nethernet_sctp_packet_writer writer;
    nethernet_sctp_packet_writer_begin(&writer, buffer, 0x01020304u);
    TEST_ASSERT_FALSE(nethernet_sctp_packet_writer_has_chunks(&writer));
    nethernet_sctp_packet_writer_begin_chunk(&writer, NETHERNET_SCTP_CHUNK_COOKIE_ACK, 0);
    nethernet_sctp_packet_writer_end_chunk(&writer);
    nethernet_sctp_packet_writer_begin_chunk(&writer, NETHERNET_SCTP_CHUNK_HEARTBEAT, 0x5a);
    nethernet_byte_writer_bytes(&writer.bytes, "abcde", 5);
    nethernet_sctp_packet_writer_end_chunk(&writer);
    TEST_ASSERT_TRUE(nethernet_sctp_packet_writer_has_chunks(&writer));

    return nethernet_sctp_packet_writer_finish(&writer);
}

static void test_round_trip(void)
{
    uint8_t buffer[NETHERNET_SCTP_PACKET_LIMIT];
    const size_t size = build_sample(buffer);
    TEST_ASSERT_EQUAL_size_t(12 + 4 + 12, size);

    nethernet_sctp_packet_reader reader;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_packet_reader_open(&reader, buffer, size));
    TEST_ASSERT_EQUAL_UINT16(NETHERNET_SCTP_PORT, reader.source_port);
    TEST_ASSERT_EQUAL_HEX32(0x01020304u, reader.verification_tag);

    nethernet_sctp_chunk chunk;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_packet_reader_next(&reader, &chunk));
    TEST_ASSERT_EQUAL_UINT8(NETHERNET_SCTP_CHUNK_COOKIE_ACK, chunk.type);
    TEST_ASSERT_EQUAL_size_t(0, chunk.size);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_packet_reader_next(&reader, &chunk));
    TEST_ASSERT_EQUAL_HEX8(0x5a, chunk.flags);
    TEST_ASSERT_EQUAL_size_t(5, chunk.size);
    TEST_ASSERT_EQUAL_MEMORY("abcde", chunk.value, 5);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CLOSED, nethernet_sctp_packet_reader_next(&reader, &chunk));
}

static void test_rejects_bad_checksums_and_layouts(void)
{
    uint8_t buffer[NETHERNET_SCTP_PACKET_LIMIT];
    size_t size = build_sample(buffer);
    nethernet_sctp_packet_reader reader;
    nethernet_sctp_chunk chunk;

    buffer[20] ^= 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_sctp_packet_reader_open(&reader, buffer, size));
    buffer[20] ^= 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_sctp_packet_reader_open(&reader, buffer, 8));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_sctp_packet_reader_open(&reader, buffer, size - 2));

    /* A chunk length running past the packet, with a valid checksum. */
    nethernet_sctp_packet_writer writer;
    nethernet_sctp_packet_writer_begin(&writer, buffer, 7);
    nethernet_sctp_packet_writer_begin_chunk(&writer, NETHERNET_SCTP_CHUNK_HEARTBEAT, 0);
    nethernet_byte_writer_u32be(&writer.bytes, 0);
    nethernet_sctp_packet_writer_end_chunk(&writer);
    buffer[15] = 64;
    size = nethernet_sctp_packet_writer_finish(&writer);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_packet_reader_open(&reader, buffer, size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_sctp_packet_reader_next(&reader, &chunk));
}

/* Builds a packet of @p size bytes holding one DATA chunk, larger than any packet this side sends. */
static void build_large_packet(uint8_t *packet, const size_t size)
{
    const size_t chunk_size = size - NETHERNET_SCTP_COMMON_HEADER_SIZE;

    memset(packet, 0x5a, size);
    packet[0] = (uint8_t)(NETHERNET_SCTP_PORT >> 8);
    packet[1] = (uint8_t)(NETHERNET_SCTP_PORT & 0xffu);
    packet[2] = (uint8_t)(NETHERNET_SCTP_PORT >> 8);
    packet[3] = (uint8_t)(NETHERNET_SCTP_PORT & 0xffu);
    memset(packet + 4, 0, 8);
    packet[12] = NETHERNET_SCTP_CHUNK_DATA;
    packet[13] = 0x07;
    packet[14] = (uint8_t)(chunk_size >> 8);
    packet[15] = (uint8_t)chunk_size;

    const uint32_t checksum = nethernet_crc32c_compute(packet, size);

    packet[8] = (uint8_t)checksum;
    packet[9] = (uint8_t)(checksum >> 8);
    packet[10] = (uint8_t)(checksum >> 16);
    packet[11] = (uint8_t)(checksum >> 24);
}

/* Peers size packets by their own path MTU: anything that fits one DTLS record is read. */
static void test_reads_packets_above_the_send_limit(void)
{
    static uint8_t packet[NETHERNET_SCTP_RECEIVE_PACKET_LIMIT + 4];
    nethernet_sctp_packet_reader reader;
    nethernet_sctp_chunk chunk;

    build_large_packet(packet, 1200);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_packet_reader_open(&reader, packet, 1200));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_packet_reader_next(&reader, &chunk));
    TEST_ASSERT_EQUAL_UINT8(NETHERNET_SCTP_CHUNK_DATA, chunk.type);
    TEST_ASSERT_EQUAL_size_t(1200 - NETHERNET_SCTP_COMMON_HEADER_SIZE - NETHERNET_SCTP_CHUNK_HEADER_SIZE, chunk.size);

    build_large_packet(packet, NETHERNET_SCTP_RECEIVE_PACKET_LIMIT);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_sctp_packet_reader_open(&reader, packet, NETHERNET_SCTP_RECEIVE_PACKET_LIMIT));

    build_large_packet(packet, NETHERNET_SCTP_RECEIVE_PACKET_LIMIT + 4);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_sctp_packet_reader_open(&reader, packet, NETHERNET_SCTP_RECEIVE_PACKET_LIMIT + 4));
}

static void test_writer_detects_overflow(void)
{
    uint8_t buffer[NETHERNET_SCTP_PACKET_LIMIT];
    static uint8_t large[NETHERNET_SCTP_PACKET_LIMIT];
    nethernet_sctp_packet_writer writer;
    nethernet_sctp_packet_writer_begin(&writer, buffer, 1);
    TEST_ASSERT_EQUAL_size_t(NETHERNET_SCTP_PACKET_LIMIT - 12, nethernet_sctp_packet_writer_room(&writer));
    nethernet_sctp_packet_writer_begin_chunk(&writer, NETHERNET_SCTP_CHUNK_DATA, 0);
    nethernet_byte_writer_bytes(&writer.bytes, large, sizeof(large));
    nethernet_sctp_packet_writer_end_chunk(&writer);
    TEST_ASSERT_EQUAL_size_t(0, nethernet_sctp_packet_writer_finish(&writer));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_round_trip);
    RUN_TEST(test_rejects_bad_checksums_and_layouts);
    RUN_TEST(test_reads_packets_above_the_send_limit);
    RUN_TEST(test_writer_detects_overflow);

    return UNITY_END();
}
