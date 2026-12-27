# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Security group: keys, certificates, TLS, DTLS, signed tokens and player identities.

add_subdirectory(crypto)
add_subdirectory(tls)
add_subdirectory(dtls)
add_subdirectory(jose)
add_subdirectory(identity)
