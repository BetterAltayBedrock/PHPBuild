/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file test_certificates.h
 * @brief PEM fixtures for TLS tests: a test authority and a certificate for localhost and 127.0.0.1 signed by it.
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
