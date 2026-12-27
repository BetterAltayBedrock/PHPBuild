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
 * @file jose_names.h
 * @brief Member names and values of JWS headers and JSON Web Keys (RFC 7515, RFC 7517 and RFC 7518).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_JOSE_JOSE_NAMES_H
#define NETHERNET_SECURITY_JOSE_JOSE_NAMES_H

/** @brief Members of headers and keys. */
#define NETHERNET_JOSE_KEY_ALG "alg"
#define NETHERNET_JOSE_KEY_KID "kid"

/** @brief Members of a header. */
#define NETHERNET_JOSE_KEY_TYP "typ"
#define NETHERNET_JOSE_KEY_X5U "x5u"

/** @brief Members of a key: type, curve and point, or modulus and exponent. */
#define NETHERNET_JOSE_KEY_KTY "kty"
#define NETHERNET_JOSE_KEY_CRV "crv"
#define NETHERNET_JOSE_KEY_X   "x"
#define NETHERNET_JOSE_KEY_Y   "y"
#define NETHERNET_JOSE_KEY_N   "n"
#define NETHERNET_JOSE_KEY_E   "e"

/** @brief List of a key set. */
#define NETHERNET_JOSE_KEY_KEYS "keys"

/** @brief Signature algorithms. */
#define NETHERNET_JOSE_VALUE_ES256 "ES256"
#define NETHERNET_JOSE_VALUE_ES384 "ES384"
#define NETHERNET_JOSE_VALUE_RS256 "RS256"

/** @brief Key types and curves. */
#define NETHERNET_JOSE_VALUE_EC    "EC"
#define NETHERNET_JOSE_VALUE_RSA   "RSA"
#define NETHERNET_JOSE_VALUE_P_256 "P-256"
#define NETHERNET_JOSE_VALUE_P_384 "P-384"

/** @brief Value of "typ" of a token. */
#define NETHERNET_JOSE_VALUE_JWT "JWT"

#endif /* NETHERNET_SECURITY_JOSE_JOSE_NAMES_H */
