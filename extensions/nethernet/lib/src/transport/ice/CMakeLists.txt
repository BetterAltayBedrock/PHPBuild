# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# ICE module: STUN messages and the connectivity agent.

nethernet_add_objects(nethernet_objects ice_agent.c ice_candidate.c ice_credentials.c ice_server_url.c stun_binding.c
                      stun_message.c stun_writer.c)
