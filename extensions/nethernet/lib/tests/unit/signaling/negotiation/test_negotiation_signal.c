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
 * @file test_negotiation_signal.c
 * @brief Tests for the signals of a negotiation.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "signaling/negotiation/negotiation_signal.h"
#include "unity.h"

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_signal_round_trip(void)
{
    const char *text = "CANDIDATEADD 18446744073709551615 candidate:1 1 udp 2122260223 10.0.0.2 19132 typ host";
    nethernet_negotiation_signal signal;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_negotiation_signal_parse(text, strlen(text), &signal));
    TEST_ASSERT_EQUAL_INT(NETHERNET_NEGOTIATION_CANDIDATE_ADD, signal.kind);
    TEST_ASSERT_EQUAL_UINT64(UINT64_MAX, signal.connection_id);
    TEST_ASSERT_EQUAL_size_t(strlen("candidate:1 1 udp 2122260223 10.0.0.2 19132 typ host"), signal.data_size);

    char buffer[128];
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_negotiation_signal_format(&signal, buffer, sizeof(buffer), &size));
    TEST_ASSERT_EQUAL_size_t(strlen(text), size);
    TEST_ASSERT_EQUAL_MEMORY(text, buffer, size);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_BUFFER_TOO_SMALL,
                          nethernet_negotiation_signal_format(&signal, buffer, 10, &size));
    TEST_ASSERT_EQUAL_size_t(strlen(text), size);

    const nethernet_negotiation_signal error = {
        .kind = NETHERNET_NEGOTIATION_CONNECT_ERROR,
        .connection_id = 7,
        .data = NULL,
        .data_size = 0,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_negotiation_signal_format(&error, buffer, sizeof(buffer), &size));
    TEST_ASSERT_EQUAL_MEMORY("CONNECTERROR 7 ", buffer, size);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_negotiation_signal_parse("CONNECTERROR 7", 14, &signal));
    TEST_ASSERT_EQUAL_size_t(0, signal.data_size);
}

static void test_signal_rejects_malformed_text(void)
{
    nethernet_negotiation_signal signal;
    const char *cases[] = {
        "",
        "CONNECTREQUEST",
        "CONNECTREQUEST ",
        "CONNECTREQUEST x1 data",
        "CONNECTREQUESTS 1 data",
        "CONNECTREQUEST 18446744073709551616 data",
    };

    for (size_t index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                              nethernet_negotiation_signal_parse(cases[index], strlen(cases[index]), &signal));
    }
}

static void test_signal_kinds_have_names(void)
{
    TEST_ASSERT_EQUAL_STRING("CONNECTREQUEST", nethernet_negotiation_kind_name(NETHERNET_NEGOTIATION_CONNECT_REQUEST));
    TEST_ASSERT_EQUAL_STRING("CONNECTERROR", nethernet_negotiation_kind_name(NETHERNET_NEGOTIATION_CONNECT_ERROR));
    TEST_ASSERT_EQUAL_STRING("UNKNOWN", nethernet_negotiation_kind_name(NETHERNET_NEGOTIATION_KIND_COUNT));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_signal_round_trip);
    RUN_TEST(test_signal_rejects_malformed_text);
    RUN_TEST(test_signal_kinds_have_names);

    return UNITY_END();
}
