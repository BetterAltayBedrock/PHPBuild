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
 * @file test_certificates.h
 * @brief PEM fixtures for TLS tests: a test authority and a certificate for localhost and 127.0.0.1 signed by it.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TESTS_TEST_CERTIFICATES_H
#define NETHERNET_TESTS_TEST_CERTIFICATES_H

/** @brief Certificate of the test authority. */
extern const char test_authority_pem[];

/** @brief Certificate for "localhost" and 127.0.0.1, valid until 2046. */
extern const char test_server_certificate_pem[];

/** @brief Private key of the server certificate, PKCS #8 without encryption. */
extern const char test_server_key_pem[];

#endif /* NETHERNET_TESTS_TEST_CERTIFICATES_H */
