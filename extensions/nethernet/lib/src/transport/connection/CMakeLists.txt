# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Connection module: message segmentation and the DTLS, SCTP and data channel layers of a connection.

nethernet_add_objects(nethernet_objects connection.c connection_layers.c segment_count.c segment_reassembler.c)
