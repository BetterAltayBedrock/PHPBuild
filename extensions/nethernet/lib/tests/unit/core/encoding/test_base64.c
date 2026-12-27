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
 * @file test_base64.c
 * @brief Tests for base64 with the RFC 4648 vectors.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "core/encoding/base64.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_rfc4648_vectors(void)
{
    for (size_t index = 0; index < 7; ++index) {
        static const char *const inputs[] = {"", "f", "fo", "foo", "foob", "fooba", "foobar"};
        static const char *const standard[] = {"", "Zg==", "Zm8=", "Zm9v", "Zm9vYg==", "Zm9vYmE=", "Zm9vYmFy"};
        static const char *const url[] = {"", "Zg", "Zm8", "Zm9v", "Zm9vYg", "Zm9vYmE", "Zm9vYmFy"};
        char text[16];
        uint8_t bytes[16];
        const size_t size = strlen(inputs[index]);
        size_t written = nethernet_base64_encode(inputs[index], size, NETHERNET_BASE64_STANDARD, text, sizeof(text));
        TEST_ASSERT_EQUAL_size_t(strlen(standard[index]), written);
        TEST_ASSERT_TRUE(memcmp(standard[index], text, written) == 0);
        written = nethernet_base64_encode(inputs[index], size, NETHERNET_BASE64_URL, text, sizeof(text));
        TEST_ASSERT_EQUAL_size_t(strlen(url[index]), written);
        TEST_ASSERT_TRUE(memcmp(url[index], text, written) == 0);

        size_t decoded = 0;
        TEST_ASSERT_TRUE(nethernet_base64_decode(standard[index], strlen(standard[index]), NETHERNET_BASE64_STANDARD,
                                                 bytes, sizeof(bytes), &decoded));
        TEST_ASSERT_EQUAL_size_t(size, decoded);
        TEST_ASSERT_TRUE(memcmp(inputs[index], bytes, size) == 0);
        TEST_ASSERT_TRUE(nethernet_base64_decode(url[index], strlen(url[index]), NETHERNET_BASE64_URL, bytes,
                                                 sizeof(bytes), &decoded));
        TEST_ASSERT_EQUAL_size_t(size, decoded);
    }
}

static void test_url_alphabet_and_rejections(void)
{
    const uint8_t bytes[] = {0xfb, 0xff, 0xbf};
    char text[8];
    TEST_ASSERT_EQUAL_size_t(4, nethernet_base64_encode(bytes, 3, NETHERNET_BASE64_URL, text, sizeof(text)));
    TEST_ASSERT_EQUAL_MEMORY("-_-_", text, 4);
    TEST_ASSERT_EQUAL_size_t(0, nethernet_base64_encode(bytes, 3, NETHERNET_BASE64_URL, text, 3));

    uint8_t out[8];
    size_t size = 0;
    TEST_ASSERT_FALSE(nethernet_base64_decode("Zm9", 3, NETHERNET_BASE64_STANDARD, out, sizeof(out), &size));
    TEST_ASSERT_FALSE(nethernet_base64_decode("Zm+v", 4, NETHERNET_BASE64_URL, out, sizeof(out), &size));
    TEST_ASSERT_FALSE(nethernet_base64_decode("Zh==", 4, NETHERNET_BASE64_STANDARD, out, sizeof(out), &size));
    TEST_ASSERT_FALSE(nethernet_base64_decode("Z", 1, NETHERNET_BASE64_URL, out, sizeof(out), &size));
    TEST_ASSERT_FALSE(nethernet_base64_decode("Zm9vYmFy", 8, NETHERNET_BASE64_STANDARD, out, 5, &size));
    TEST_ASSERT_TRUE(nethernet_base64_decode("Zg==", 4, NETHERNET_BASE64_URL, out, sizeof(out), &size));
    TEST_ASSERT_EQUAL_size_t(1, size);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_rfc4648_vectors);
    RUN_TEST(test_url_alphabet_and_rejections);

    return UNITY_END();
}
