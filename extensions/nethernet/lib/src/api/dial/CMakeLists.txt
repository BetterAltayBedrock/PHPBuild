# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Copyright (c) 2026 The BetterAltay contributors
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Dial module: client side of endpoint signaling.

nethernet_add_objects(nethernet_objects dial_relay.c endpoint_dial.c host_answer.c lan_dial.c lan_scan.c
                      player_identity.c xbox_dial.c xbox_dial_note.c xbox_dial_session.c)
