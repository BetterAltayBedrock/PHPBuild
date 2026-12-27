# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Memory module: providers, the memory budget, byte queues and the route table.

nethernet_add_objects(nethernet_objects byte_queue.c default_allocator.c memory_budget.c metered_allocator.c
                      route_table.c)
