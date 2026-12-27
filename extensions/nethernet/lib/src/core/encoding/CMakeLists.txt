# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Encoding module: decimal text and bounds-checked binary readers and writers.

nethernet_add_objects(nethernet_objects base64.c byte_reader.c byte_writer.c civil_time.c crc32.c crc32c.c
                      decimal_text.c rfc3339_time.c text_builder.c)
