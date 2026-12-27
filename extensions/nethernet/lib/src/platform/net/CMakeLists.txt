# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Network module: socket layer start-up, addresses, the event loop and UDP and TCP sockets.

add_subdirectory(network_stack)
add_subdirectory(socket_address)
add_subdirectory(event_loop)
add_subdirectory(udp_socket)
add_subdirectory(tcp_stream)
add_subdirectory(tcp_listener)
add_subdirectory(interface_addresses)
add_subdirectory(byte_stream)
