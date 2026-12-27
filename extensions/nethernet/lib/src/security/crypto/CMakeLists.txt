# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Crypto module: library start-up, random bytes, digests, HMAC keys and certificates.

nethernet_add_objects(nethernet_objects certificate.c constant_time.c digest.c hmac_key.c proof_key.c
                      public_key_info.c random.c random_uuid.c secure_zero.c signing_key.c text_copy.c
                      verification_key.c)
add_subdirectory(crypto_library)
