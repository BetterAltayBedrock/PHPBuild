# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Channel module: WebRTC data channels negotiated in band over an SCTP association.

nethernet_add_objects(nethernet_objects data_channel.c data_channel_registry.c dcep_message.c)
