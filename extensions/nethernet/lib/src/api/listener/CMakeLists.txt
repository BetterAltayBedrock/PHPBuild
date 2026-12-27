# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Listener module: host side of endpoint signaling across the workers of the runtime.

nethernet_add_objects(nethernet_objects listener.c listener_conversation.c listener_gate.c listener_join.c
                      listener_lan.c listener_lifecycle.c listener_servers.c listener_xbox.c)
