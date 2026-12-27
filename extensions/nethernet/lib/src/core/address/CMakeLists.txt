# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Address module: nethernet_address and the IPv4 and IPv6 text forms.

nethernet_add_objects(nethernet_objects address.c address_compare.c ipv4_text.c ipv6_text.c)
