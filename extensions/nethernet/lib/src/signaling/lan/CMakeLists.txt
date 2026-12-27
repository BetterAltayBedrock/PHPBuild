# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# LAN module: discovery and negotiation datagrams on UDP port 7551.

nethernet_add_objects(nethernet_objects lan_cipher.c lan_packet.c lan_route.c lan_server_data.c lan_signaling.c)
