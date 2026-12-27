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
 * @file test_http_url.c
 * @brief Tests of URL parsing.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "web/http/http_url.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_parts_and_defaults(void)
{
    nethernet_http_url url;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_http_url_parse("https://Auth.Example.net/.well-known/openid-configuration", &url));
    TEST_ASSERT_TRUE(url.https);
    TEST_ASSERT_EQUAL_UINT16(443, url.port);
    TEST_ASSERT_EQUAL_STRING("Auth.Example.net", url.host);
    TEST_ASSERT_EQUAL_STRING("Auth.Example.net", url.authority);
    TEST_ASSERT_EQUAL_STRING("/.well-known/openid-configuration", url.target);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_http_url_parse("http://example.org:8080?a=1#frag", &url));
    TEST_ASSERT_FALSE(url.https);
    TEST_ASSERT_EQUAL_UINT16(8080, url.port);
    TEST_ASSERT_EQUAL_STRING("example.org:8080", url.authority);
    TEST_ASSERT_EQUAL_STRING("/?a=1", url.target);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_http_url_parse("http://[::1]:7551/v1/join", &url));
    TEST_ASSERT_EQUAL_STRING("::1", url.host);
    TEST_ASSERT_EQUAL_STRING("[::1]:7551", url.authority);
    TEST_ASSERT_EQUAL_UINT16(7551, url.port);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_http_url_parse("http://host", &url));
    TEST_ASSERT_EQUAL_STRING("/", url.target);
    TEST_ASSERT_EQUAL_UINT16(80, url.port);
}

static void test_refusals(void)
{
    nethernet_http_url url;
    static const char *const refused[] = {
        "ftp://example.org/",     "https://user@example.org/", "https:///path",          "https://exa mple.org/",
        "https://example.org:0/", "https://example.org:70000", "https://example.org:x/", "https://[::1/",
        "https://[::1]x/",        "https://example.org/a b",   "example.org/path",       "",
    };

    for (size_t index = 0; index < sizeof(refused) / sizeof(refused[0]); ++index) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(NETHERNET_STATUS_MALFORMED, nethernet_http_url_parse(refused[index], &url),
                                      refused[index]);
    }

    char long_host[300];
    memset(long_host, 'a', sizeof(long_host));
    memcpy(long_host, "http://", 7);
    long_host[sizeof(long_host) - 1] = '\0';
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_http_url_parse(long_host, &url));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_parts_and_defaults);
    RUN_TEST(test_refusals);

    return UNITY_END();
}
