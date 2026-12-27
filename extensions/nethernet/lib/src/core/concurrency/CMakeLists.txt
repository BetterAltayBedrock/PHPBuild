# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Concurrency module: atomics, the MPSC queue and threads.

nethernet_add_objects(nethernet_objects mpsc_queue.c)
add_subdirectory(thread)
