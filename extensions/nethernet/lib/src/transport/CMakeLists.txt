# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Copyright (c) 2026 The BetterAltay contributors
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Transport group: the protocols of a connection, from ICE and TURN to data channels.

add_subdirectory(ice)
add_subdirectory(turn)
add_subdirectory(sctp)
add_subdirectory(channel)
add_subdirectory(sdp)
add_subdirectory(connection)
