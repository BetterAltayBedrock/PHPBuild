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
 * @file tf_psa_crypto_user_config.h
 * @brief TF-PSA-Crypto settings applied on top of its default configuration for libnethernet.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_CRYPTO_MBEDTLS_CONFIG_TF_PSA_CRYPTO_USER_CONFIG_H
#define NETHERNET_SECURITY_CRYPTO_MBEDTLS_CONFIG_TF_PSA_CRYPTO_USER_CONFIG_H

/*
 * PSA crypto is shared by every worker thread, so its internal state needs locking. Linux uses the
 * pthread layer; Windows provides SRW locks and condition variables through threading_alt.h.
 */
#define MBEDTLS_THREADING_C

#ifdef _WIN32
#  define MBEDTLS_THREADING_ALT
#else
#  define MBEDTLS_THREADING_PTHREAD
#endif

#endif /* NETHERNET_SECURITY_CRYPTO_MBEDTLS_CONFIG_TF_PSA_CRYPTO_USER_CONFIG_H */
