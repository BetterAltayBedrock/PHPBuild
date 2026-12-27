# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Developed and maintained by the BetterAltay contributors.
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Timing module: monotonic clock, timers and the timer wheel.

nethernet_add_objects(nethernet_objects timer.c timer_wheel.c)
add_subdirectory(monotonic_clock)
