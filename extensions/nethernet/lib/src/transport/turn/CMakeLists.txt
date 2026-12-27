# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# TURN module: server settings, codec, credentials, peers and the allocation state machine.

nethernet_add_objects(nethernet_objects relay_server.c turn_channel_data.c turn_client.c turn_credentials.c
                      turn_peer_table.c turn_stream_framer.c)
