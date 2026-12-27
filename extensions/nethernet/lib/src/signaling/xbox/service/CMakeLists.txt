# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Xbox services: signaling, the session directory and multiplayer tokens of a signed-in account.

nethernet_add_objects(nethernet_objects xbox_messaging_message.c xbox_multiplayer_token.c xbox_session_publisher.c
                      xbox_signaling.c xbox_signaling_message.c)
