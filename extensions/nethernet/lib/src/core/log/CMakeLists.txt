# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Log module: the logger of the public headers, and the categories and field names of the records of the library.

nethernet_add_objects(nethernet_objects log_categories.c logger.c)
