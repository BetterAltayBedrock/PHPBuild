# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Copyright (c) 2026 The BetterAltay contributors
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# WebSocket module: frames (RFC 6455), the opening handshake and a client over TCP or TLS.

nethernet_add_objects(nethernet_objects websocket_client.c websocket_frame.c websocket_handshake.c)
