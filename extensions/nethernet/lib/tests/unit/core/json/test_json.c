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
 * @file test_json.c
 * @brief Tests for the JSON reader and writer.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "core/json/json_reader.h"
#include "core/json/json_writer.h"
#include "unity.h"

static nethernet_json_token tokens[64];
static nethernet_json_document document;

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static nethernet_status parse(const char *text)
{
    return nethernet_json_parse(text, strlen(text), tokens, 64, &document);
}

static void test_reads_members_elements_and_values(void)
{
    const char *text =
        " {\"name\":\"Dedicated Server\",\"protocol\":2177,\"version\":\"1.26.50\",\"players\":[1,-2,3],"
        "\"nested\":{\"k\\u0041y\":true,\"none\":null},\"esc\":\"a\\\"b\\\\c\\n\\u00e9\\ud83d\\ude00\"} ";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, parse(text));
    TEST_ASSERT_EQUAL_INT(NETHERNET_JSON_OBJECT, nethernet_json_type_of(&document, 0));
    TEST_ASSERT_EQUAL_UINT32(12, document.tokens[0].children);

    char buffer[64];
    size_t size = 0;
    const size_t name = nethernet_json_member(&document, 0, "name");
    TEST_ASSERT_TRUE(nethernet_json_string(&document, name, buffer, sizeof(buffer), &size));
    TEST_ASSERT_EQUAL_STRING("Dedicated Server", buffer);

    int64_t number = 0;
    TEST_ASSERT_TRUE(nethernet_json_integer(&document, nethernet_json_member(&document, 0, "protocol"), &number));
    TEST_ASSERT_EQUAL_INT64(2177, number);
    const size_t players = nethernet_json_member(&document, 0, "players");
    TEST_ASSERT_TRUE(nethernet_json_integer(&document, nethernet_json_element(&document, players, 1), &number));
    TEST_ASSERT_EQUAL_INT64(-2, number);
    TEST_ASSERT_EQUAL_size_t(SIZE_MAX, nethernet_json_element(&document, players, 3));

    const size_t nested = nethernet_json_member(&document, 0, "nested");
    TEST_ASSERT_EQUAL_INT(NETHERNET_JSON_TRUE,
                          nethernet_json_type_of(&document, nethernet_json_member(&document, nested, "kAy")));
    TEST_ASSERT_EQUAL_INT(NETHERNET_JSON_NULL,
                          nethernet_json_type_of(&document, nethernet_json_member(&document, nested, "none")));
    TEST_ASSERT_EQUAL_size_t(SIZE_MAX, nethernet_json_member(&document, 0, "missing"));
    TEST_ASSERT_EQUAL_size_t(SIZE_MAX, nethernet_json_member(&document, players, "x"));

    TEST_ASSERT_TRUE(
        nethernet_json_string(&document, nethernet_json_member(&document, 0, "esc"), buffer, sizeof(buffer), &size));
    TEST_ASSERT_EQUAL_STRING("a\"b\\c\n\xc3\xa9\xf0\x9f\x98\x80", buffer);
    TEST_ASSERT_FALSE(nethernet_json_string(&document, name, buffer, 5, &size));
}

static void test_rejects_invalid_documents(void)
{
    const char *cases[] = {
        "",        "{",        "{\"a\"}", "{\"a\":1,}",  "[1,]",  "01",          "1.", "1e",
        "\"\\x\"", "\"\x01\"", "tru",     "{\"a\":1} x", "{1:2}", "[\"\\u12\"]", "-",  "nul",
    };

    for (size_t index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(NETHERNET_STATUS_MALFORMED, parse(cases[index]), cases[index]);
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_LIMIT_REACHED, nethernet_json_parse("[1,2,3]", 7, tokens, 3, &document));
    char deep[80];
    memset(deep, '[', 40);
    memset(deep + 40, ']', 40);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_LIMIT_REACHED, nethernet_json_parse(deep, 80, tokens, 64, &document));

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, parse("[1.5, 9223372036854775808, \"\\udc00\"]"));
    int64_t number = 0;
    char buffer[8];
    size_t size = 0;
    TEST_ASSERT_FALSE(nethernet_json_integer(&document, 1, &number));
    TEST_ASSERT_FALSE(nethernet_json_integer(&document, 2, &number));
    TEST_ASSERT_FALSE(nethernet_json_string(&document, 3, buffer, sizeof(buffer), &size));
    /* A reader that compares C strings would not see what follows the zero. */
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, parse("[\"a\\u0000b\"]"));
    TEST_ASSERT_FALSE(nethernet_json_string(&document, 1, buffer, sizeof(buffer), &size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, parse("-9223372036854775808"));
    TEST_ASSERT_TRUE(nethernet_json_integer(&document, 0, &number));
    TEST_ASSERT_EQUAL_INT64(INT64_MIN, number);
}

static void test_writer_produces_compact_canonical_text(void)
{
    char buffer[128];
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, buffer, sizeof(buffer));
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, "fingerprint");
    nethernet_json_writer_begin_array(&writer);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, "algorithm");
    nethernet_json_writer_string(&writer, "sha-256");
    nethernet_json_writer_key(&writer, "digest");
    nethernet_json_writer_string(&writer, "AB:CD");
    nethernet_json_writer_end_object(&writer);
    nethernet_json_writer_end_array(&writer);
    nethernet_json_writer_key(&writer, "n");
    nethernet_json_writer_integer(&writer, -42);
    nethernet_json_writer_key(&writer, "q");
    nethernet_json_writer_string(&writer, "a\"\\\n\x01");
    nethernet_json_writer_key(&writer, "t");
    nethernet_json_writer_boolean(&writer, true);
    nethernet_json_writer_end_object(&writer);
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_json_writer_finish(&writer, &size));
    TEST_ASSERT_EQUAL_STRING("{\"fingerprint\":[{\"algorithm\":\"sha-256\",\"digest\":\"AB:CD\"}],\"n\":-42,"
                             "\"q\":\"a\\\"\\\\\\n\\u0001\",\"t\":true}",
                             buffer);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_json_parse(buffer, size, tokens, 64, &document));

    nethernet_json_writer_init(&writer, buffer, 4);
    nethernet_json_writer_begin_array(&writer);
    nethernet_json_writer_integer(&writer, 12345);
    nethernet_json_writer_end_array(&writer);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_BUFFER_TOO_SMALL, nethernet_json_writer_finish(&writer, &size));
    TEST_ASSERT_EQUAL_size_t(7, size);

    nethernet_json_writer_init(&writer, buffer, sizeof(buffer));
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, "open");
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_STATE, nethernet_json_writer_finish(&writer, &size));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_reads_members_elements_and_values);
    RUN_TEST(test_rejects_invalid_documents);
    RUN_TEST(test_writer_produces_compact_canonical_text);

    return UNITY_END();
}
