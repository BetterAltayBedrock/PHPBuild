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
 * @file test_sctp_control.c
 * @brief Tests for the SCTP retransmission timeout, congestion window and state cookie.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/crypto/crypto_library/crypto_library.h"
#include "transport/sctp/sctp_congestion.h"
#include "transport/sctp/sctp_constants.h"
#include "transport/sctp/sctp_rto.h"
#include "transport/sctp/sctp_state_cookie.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_rto_follows_samples_and_backs_off(void)
{
    nethernet_sctp_rto rto;
    nethernet_sctp_rto_init(&rto);
    TEST_ASSERT_EQUAL_UINT64(NETHERNET_SCTP_RTO_INITIAL_MS, rto.timeout);
    nethernet_sctp_rto_sample(&rto, 100);
    TEST_ASSERT_EQUAL_UINT64(300, rto.timeout);
    nethernet_sctp_rto_sample(&rto, 100);
    TEST_ASSERT_EQUAL_UINT64(248, rto.timeout);

    for (int index = 0; index < 20; ++index) {
        nethernet_sctp_rto_sample(&rto, 10);
    }

    TEST_ASSERT_EQUAL_UINT64(NETHERNET_SCTP_RTO_MIN_MS, rto.timeout);

    for (int index = 0; index < 10; ++index) {
        nethernet_sctp_rto_back_off(&rto);
    }

    TEST_ASSERT_EQUAL_UINT64(NETHERNET_SCTP_RTO_MAX_MS, rto.timeout);
}

static void test_congestion_window_grows_and_collapses(void)
{
    enum { packet = NETHERNET_SCTP_FRAGMENT_LIMIT, initial_window = 4 * packet < 4380 ? 4 * packet : 4380 };
    nethernet_sctp_congestion congestion;
    nethernet_sctp_congestion_init(&congestion, 64 * 1024);
    const size_t initial = congestion.window;
    TEST_ASSERT_EQUAL_size_t(initial_window, initial);

    nethernet_sctp_congestion_on_ack(&congestion, 2000, initial - 1, true, 10);
    TEST_ASSERT_EQUAL_size_t(initial, congestion.window);
    nethernet_sctp_congestion_on_ack(&congestion, 2000, initial, true, 11);
    TEST_ASSERT_EQUAL_size_t(initial + packet, congestion.window);

    nethernet_sctp_congestion_on_fast_retransmit(&congestion, 50);
    TEST_ASSERT_TRUE(congestion.in_fast_recovery);
    TEST_ASSERT_EQUAL_size_t(4 * packet, congestion.window);
    nethernet_sctp_congestion_on_fast_retransmit(&congestion, 60);
    TEST_ASSERT_EQUAL_UINT32(50, congestion.recovery_exit);
    nethernet_sctp_congestion_on_ack(&congestion, 500, 100000, true, 49);
    TEST_ASSERT_EQUAL_size_t(4 * packet, congestion.window);
    nethernet_sctp_congestion_on_ack(&congestion, 500, 100000, true, 50);
    TEST_ASSERT_FALSE(congestion.in_fast_recovery);
    TEST_ASSERT_EQUAL_size_t((4 * packet) + 500, congestion.window);

    congestion.threshold = 0;
    const size_t window = congestion.window;

    for (int index = 0; index < 5; ++index) {
        nethernet_sctp_congestion_on_ack(&congestion, packet, 100000, true, 60);
    }

    TEST_ASSERT_EQUAL_size_t(window + packet, congestion.window);
    nethernet_sctp_congestion_on_timeout(&congestion);
    TEST_ASSERT_EQUAL_size_t(packet, congestion.window);
}

static void test_cookie_round_trip_and_tampering(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    nethernet_hmac_key key;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_hmac_key_import_sha1(&key, "cookie secret", 13));
    const nethernet_sctp_state_cookie cookie = {
        .created_ms = 123456789,
        .local_tag = 1,
        .peer_tag = 2,
        .local_tsn = 3,
        .peer_tsn = 4,
        .peer_window = 5,
        .outbound = 6,
        .inbound = 7,
        .peer_forward_tsn = true,
        .peer_reconfig = false,
    };
    uint8_t sealed[NETHERNET_SCTP_COOKIE_SIZE];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_state_cookie_seal(&key, &cookie, sealed));

    nethernet_sctp_state_cookie opened;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_state_cookie_open(&key, sealed, sizeof(sealed), &opened));
    TEST_ASSERT_EQUAL_UINT64(123456789, opened.created_ms);
    TEST_ASSERT_EQUAL_UINT32(2, opened.peer_tag);
    TEST_ASSERT_EQUAL_UINT32(5, opened.peer_window);
    TEST_ASSERT_EQUAL_UINT16(7, opened.inbound);
    TEST_ASSERT_TRUE(opened.peer_forward_tsn);
    TEST_ASSERT_FALSE(opened.peer_reconfig);

    sealed[10] ^= 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_AUTH_FAILED,
                          nethernet_sctp_state_cookie_open(&key, sealed, sizeof(sealed), &opened));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_sctp_state_cookie_open(&key, sealed, 10, &opened));
    nethernet_hmac_key_destroy(&key);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_rto_follows_samples_and_backs_off);
    RUN_TEST(test_congestion_window_grows_and_collapses);
    RUN_TEST(test_cookie_round_trip_and_tampering);

    return UNITY_END();
}
