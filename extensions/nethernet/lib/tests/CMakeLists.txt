# Copyright 2026 https://github.com/BetterAltayBedrock by JoseLuisHD
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# Unit tests of libnethernet, one program for each file, and a load test. Built with -DNETHERNET_BUILD_TESTS=ON.
#
# Author: https://github.com/BetterAltayBedrock by JoseLuisHD

include(FetchContent)

# Unity 2.7.0, pinned by commit.
FetchContent_Declare(unity
    GIT_REPOSITORY "https://github.com/ThrowTheSwitch/Unity.git"
    GIT_TAG b6763fbd9cedfacaa89e2ad9fd00d615a234e355)
FetchContent_MakeAvailable(unity)
target_compile_definitions(unity PUBLIC UNITY_INCLUDE_DOUBLE UNITY_SUPPORT_64)

if(MSVC)
    # Unity asks for every warning of MSVC, also those that are only notes.
    target_compile_options(unity PRIVATE /wd5045 /wd4710 /wd4711)
endif()

file(GLOB support_sources CONFIGURE_DEPENDS support/*.c)
add_library(nethernet_test_support STATIC ${support_sources})
target_include_directories(nethernet_test_support PUBLIC support "${NETHERNET_ROOT}/src")
target_link_libraries(nethernet_test_support PUBLIC nethernet_objects)
nethernet_apply_compiler_settings(nethernet_test_support)

file(GLOB_RECURSE tests CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/unit" unit/test_*.c)

if(WIN32)
    list(FILTER tests EXCLUDE REGEX "_unix\\.c$")
endif()

foreach(source IN LISTS tests)
    string(REGEX REPLACE "\\.c$" "" name "${source}")
    string(REPLACE "/" "_" target "nethernet_${name}")
    add_executable(${target} "unit/${source}")
    target_link_libraries(${target} PRIVATE nethernet_test_support unity)
    nethernet_apply_compiler_settings(${target})
    add_test(NAME ${name} COMMAND ${target})
    set_tests_properties(${name} PROPERTIES TIMEOUT 60)
endforeach()

add_executable(nethernet_load_sessions load/load_sessions.c)
target_include_directories(nethernet_load_sessions PRIVATE "${NETHERNET_ROOT}/src")
target_link_libraries(nethernet_load_sessions PRIVATE nethernet_objects)
nethernet_apply_compiler_settings(nethernet_load_sessions)
add_test(NAME load/sessions COMMAND nethernet_load_sessions --sessions 64 --messages 20 --limit 60)
set_tests_properties(load/sessions PROPERTIES TIMEOUT 120)
