# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Authorization module: discovery of the Minecraft services and keys of the authentication service.

nethernet_add_objects(nethernet_objects discovery_document.c openid_configuration.c service_key_cache.c)
