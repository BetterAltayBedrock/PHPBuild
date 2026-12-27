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
 * @file test_certificates.c
 * @brief PEM fixtures for TLS tests.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "test_certificates.h"

const char test_authority_pem[] = "-----BEGIN CERTIFICATE-----\n"
                                  "MIIBmTCCAT+gAwIBAgIUFAEuZOJgQGg26L1afUVIKkxvZewwCgYIKoZIzj0EAwIw\n"
                                  "IjEgMB4GA1UEAwwXbGliYmVuZXQgdGVzdCBhdXRob3JpdHkwHhcNMjYxMjA1MDAx\n"
                                  "NDM2WhcNNDYxMTMwMDAxNDM2WjAiMSAwHgYDVQQDDBdsaWJiZW5ldCB0ZXN0IGF1\n"
                                  "dGhvcml0eTBZMBMGByqGSM49AgEGCCqGSM49AwEHA0IABB16Ugw+txZ/R29JXdyp\n"
                                  "5CiHqFQSoZ5tMHfk81QBmjHWTljCC56lU31zey8CZ3gc8x5lCHQ2mruWaf6iU2Os\n"
                                  "68WjUzBRMB0GA1UdDgQWBBT54a1g2V7M+3aL+zYpobUT+DtASTAfBgNVHSMEGDAW\n"
                                  "gBT54a1g2V7M+3aL+zYpobUT+DtASTAPBgNVHRMBAf8EBTADAQH/MAoGCCqGSM49\n"
                                  "BAMCA0gAMEUCIQDec2IGpDPXYXRYfEU6/1ttm4orAFmabuXfn3pc9CXOHQIgAg5u\n"
                                  "cVN70XsmN7y1xqEvg1eGcNxID/+JpU4CxAcB6/4=\n"
                                  "-----END CERTIFICATE-----\n";

const char test_server_certificate_pem[] = "-----BEGIN CERTIFICATE-----\n"
                                           "MIIBxDCCAWugAwIBAgIUQX7Agdvfyruhm6rW455ViQ2Oc0owCgYIKoZIzj0EAwIw\n"
                                           "IjEgMB4GA1UEAwwXbGliYmVuZXQgdGVzdCBhdXRob3JpdHkwHhcNMjYxMjA1MDAx\n"
                                           "NDM2WhcNNDYxMTMwMDAxNDM2WjAUMRIwEAYDVQQDDAlsb2NhbGhvc3QwWTATBgcq\n"
                                           "hkjOPQIBBggqhkjOPQMBBwNCAAQf4H6gri0P0iT7pY6BMH/YUe9w/G47H68wbIT9\n"
                                           "n5R2qugfgSGk/ZtGNXA13cYlZ/9nJ1b9my2NGmHhgijoIe7Wo4GMMIGJMBoGA1Ud\n"
                                           "EQQTMBGCCWxvY2FsaG9zdIcEfwAAATAJBgNVHRMEAjAAMAsGA1UdDwQEAwIHgDAT\n"
                                           "BgNVHSUEDDAKBggrBgEFBQcDATAdBgNVHQ4EFgQU8KmmXREDC6RZrJOWMptlXgpm\n"
                                           "YX0wHwYDVR0jBBgwFoAU+eGtYNlezPt2i/s2KaG1E/g7QEkwCgYIKoZIzj0EAwID\n"
                                           "RwAwRAIgdzs+kATpFzeXVqJbDj+9zx5eH6+PqZi1Qkr/Zc5tZjACIBIQUspdgEjA\n"
                                           "GUyWoJm79wrdOWbYAhinY7L7fUIxZiwl\n"
                                           "-----END CERTIFICATE-----\n";

const char test_server_key_pem[] = "-----BEGIN PRIVATE KEY-----\n"
                                   "MIGHAgEAMBMGByqGSM49AgEGCCqGSM49AwEHBG0wawIBAQQgd/RtD3st9e0cuuNz\n"
                                   "3Tv8E5Xukr8SUpCt5MhC9wyIvw2hRANCAAQf4H6gri0P0iT7pY6BMH/YUe9w/G47\n"
                                   "H68wbIT9n5R2qugfgSGk/ZtGNXA13cYlZ/9nJ1b9my2NGmHhgijoIe7W\n"
                                   "-----END PRIVATE KEY-----\n";
