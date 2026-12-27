# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Session module: UDP ports shared by sessions, datagram routing and the public session object.

nethernet_add_objects(nethernet_objects reflexive_probe.c relay_link.c session.c session_credentials.c
                      session_lifecycle.c session_port.c)
