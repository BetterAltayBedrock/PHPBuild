# PHPBuild - PHP binaries and extensions for BetterAltay
# https://github.com/BetterAltayBedrock/PHPBuild
#
# Copyright (c) 2026 The BetterAltay contributors
#
# SPDX-License-Identifier: Apache-2.0
# See the LICENSE file for the full license text.

# Runtime module: workers and the public runtime.

nethernet_add_objects(nethernet_objects runtime.c runtime_timer.c worker.c)
add_subdirectory(name_resolver)
add_subdirectory(watch)
