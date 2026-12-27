# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# DTLS module: shared profiles and per-session transports over Mbed TLS.

nethernet_add_objects(nethernet_objects dtls_profile.c dtls_transport.c)
