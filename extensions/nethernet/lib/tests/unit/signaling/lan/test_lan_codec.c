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
 * @file test_lan_codec.c
 * @brief Tests of the LAN datagram protection, packets and server data.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "security/crypto/crypto_library/crypto_library.h"
#include "signaling/lan/lan_cipher.h"
#include "signaling/lan/lan_packet.h"
#include "signaling/lan/lan_server_data.h"
#include "unity.h"

static nethernet_lan_cipher cipher;

void setUp(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_cipher_init(&cipher));
}

void tearDown(void)
{
    nethernet_lan_cipher_destroy(&cipher);
}

static size_t from_hex(const char *text, uint8_t *out)
{
    const size_t size = strlen(text) / 2;

    for (size_t index = 0; index < size; ++index) {
        unsigned int value = 0;
        sscanf(text + (2 * index), "%2x", &value);
        out[index] = (uint8_t)value;
    }

    return size;
}

static size_t seal(const nethernet_lan_packet *packet, uint8_t *out, const size_t capacity)
{
    uint8_t plain[2048];
    size_t plain_size = 0;
    size_t sealed_size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_packet_write(packet, plain, sizeof(plain), &plain_size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_lan_cipher_seal(&cipher, plain, plain_size, out, capacity, &sealed_size));
    TEST_ASSERT_EQUAL_size_t(nethernet_lan_cipher_sealed_size(plain_size), sealed_size);

    return sealed_size;
}

/* Reference datagrams computed independently from the published format. */
static void test_datagrams_match_the_reference(void)
{
    uint8_t expected[256];
    uint8_t datagram[256];
    const nethernet_lan_packet request = {
        .kind = NETHERNET_LAN_PACKET_REQUEST,
        .sender_id = 0x1122334455667788u,
        .recipient_id = 0,
        .data = NULL,
        .data_size = 0,
    };
    size_t size = seal(&request, datagram, sizeof(datagram));
    size_t expected_size = from_hex("d9cdc0ee7d91a5dd1849e0febcb0c3cb441cad8301cedd837d79de311a2f9889"
                                    "0897653771e731b43266d7f0dde16ca1ff0f8709e13bf6858e2051c321db615e",
                                    expected);
    TEST_ASSERT_EQUAL_size_t(expected_size, size);
    TEST_ASSERT_EQUAL_MEMORY(expected, datagram, size);

    static const char text[] = "CONNECTREQUEST 42 v=0";
    const nethernet_lan_packet message = {
        .kind = NETHERNET_LAN_PACKET_MESSAGE,
        .sender_id = 7,
        .recipient_id = 9,
        .data = (const uint8_t *)text,
        .data_size = strlen(text),
    };
    size = seal(&message, datagram, sizeof(datagram));
    expected_size =
        from_hex("2fa9dd619c17d813d7bca4f6302ea41e9942b4b5d124fe1f5961ae1a439bd90c2d538c95b6ee9439513f2c92cda9"
                 "5574cbac0b30744594d9b1218d2700d22bec8775eda63723a972bf22b636aae1c5c47ca56a00423b16cd3d75cc"
                 "fcba5aaf75",
                 expected);
    TEST_ASSERT_EQUAL_size_t(expected_size, size);
    TEST_ASSERT_EQUAL_MEMORY(expected, datagram, size);

    uint8_t plain[256];
    uint8_t scratch[128];
    size_t plain_size = 0;
    nethernet_lan_packet read;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_lan_cipher_open(&cipher, datagram, size, plain, sizeof(plain), &plain_size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_lan_packet_read(plain, plain_size, scratch, sizeof(scratch), &read));
    TEST_ASSERT_EQUAL_INT(NETHERNET_LAN_PACKET_MESSAGE, read.kind);
    TEST_ASSERT_EQUAL_UINT64(7, read.sender_id);
    TEST_ASSERT_EQUAL_UINT64(9, read.recipient_id);
    TEST_ASSERT_EQUAL_size_t(strlen(text), read.data_size);
    TEST_ASSERT_EQUAL_MEMORY(text, read.data, read.data_size);

    datagram[0] ^= 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_IDENTITY_REJECTED,
                          nethernet_lan_cipher_open(&cipher, datagram, size, plain, sizeof(plain), &plain_size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_lan_cipher_open(&cipher, datagram, size - 1, plain, sizeof(plain), &plain_size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_lan_cipher_open(&cipher, datagram, 32, plain, 16, &plain_size));
}

static void test_server_data_round_trip(void)
{
    nethernet_lan_server_data data = {
        .name = "My World",
        .protocol = 924,
        .version = "1.26.60",
        .level = "Level",
        .players = 2,
        .max_players = 8,
        .game_type = 1,
        .editor_world = false,
        .hardcore = true,
        .accepts_online_auth = true,
        .accepts_self_signed_auth = true,
        .nonce = "",
        .connection_type = 4,
    };
    uint8_t encoded[512];
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_BUFFER_TOO_SMALL, nethernet_lan_server_data_write(&data, NULL, 0, &size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_server_data_write(&data, encoded, sizeof(encoded), &size));
    TEST_ASSERT_EQUAL_UINT8(7, encoded[0]);
    TEST_ASSERT_EQUAL_UINT8(8, encoded[1]);

    const nethernet_lan_packet response = {
        .kind = NETHERNET_LAN_PACKET_RESPONSE,
        .sender_id = 77,
        .recipient_id = 0,
        .data = encoded,
        .data_size = size,
    };
    uint8_t datagram[1024];
    const size_t sealed = seal(&response, datagram, sizeof(datagram));
    uint8_t plain[1024];
    uint8_t scratch[512];
    size_t plain_size = 0;
    nethernet_lan_packet read;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_lan_cipher_open(&cipher, datagram, sealed, plain, sizeof(plain), &plain_size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_lan_packet_read(plain, plain_size, scratch, sizeof(scratch), &read));
    TEST_ASSERT_EQUAL_INT(NETHERNET_LAN_PACKET_RESPONSE, read.kind);
    TEST_ASSERT_EQUAL_size_t(size, read.data_size);

    nethernet_lan_server_data decoded;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_server_data_read(read.data, read.data_size, &decoded));
    TEST_ASSERT_EQUAL_STRING("My World", decoded.name);
    TEST_ASSERT_EQUAL_INT32(924, decoded.protocol);
    TEST_ASSERT_EQUAL_STRING("1.26.60", decoded.version);
    TEST_ASSERT_EQUAL_INT32(2, decoded.players);
    TEST_ASSERT_EQUAL_INT32(1, decoded.game_type);
    TEST_ASSERT_TRUE(decoded.hardcore);
    TEST_ASSERT_FALSE(decoded.editor_world);
    TEST_ASSERT_EQUAL_INT32(4, decoded.connection_type);

    data.protocol = -5;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_server_data_write(&data, encoded, sizeof(encoded), &size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_server_data_read(encoded, size, &decoded));
    TEST_ASSERT_EQUAL_INT32(-5, decoded.protocol);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_lan_server_data_read(encoded, size - 1, &decoded));
    encoded[size] = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_lan_server_data_read(encoded, size + 1, &decoded));
    encoded[0] = 6;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_lan_server_data_read(encoded, size, &decoded));
}

static void test_malformed_packets(void)
{
    uint8_t scratch[64];
    nethernet_lan_packet read;
    static const uint8_t short_header[] = {20, 0, 0, 0, 1, 2, 3};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_lan_packet_read(short_header, sizeof(short_header), scratch, sizeof(scratch),
                                                    &read));

    uint8_t plain[64] = {0};
    plain[0] = 60;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_lan_packet_read(plain, 20, scratch, sizeof(scratch), &read));
    plain[0] = 20;
    plain[2] = 3;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_lan_packet_read(plain, 20, scratch, sizeof(scratch), &read));
    plain[2] = 1;
    plain[24] = 'z';
    plain[25] = '0';
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_lan_packet_read(plain, 26, scratch, sizeof(scratch), &read));

    plain[2] = 2;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_lan_packet_read(plain, 26, scratch, sizeof(scratch), &read));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_datagrams_match_the_reference);
    RUN_TEST(test_server_data_round_trip);
    RUN_TEST(test_malformed_packets);

    return UNITY_END();
}
