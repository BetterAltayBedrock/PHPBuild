# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# HTTP module: HTTP/1.1 messages, server and client over plain or TLS streams.

nethernet_add_objects(nethernet_objects http_client.c http_date.c http_fetch.c http_form.c http_message.c http_reader.c
                      http_server.c http_url.c http_writer.c)
