# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# TLS module: shared TLS profiles and TLS streams over TCP.

nethernet_add_objects(nethernet_objects tls_profile.c tls_stream.c)
add_subdirectory(system_trust_anchors)
