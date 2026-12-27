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
# libnethernet: the NetherNet transport of Minecraft: Bedrock Edition, for Windows and Linux.
#
# NETHERNET_MBEDTLS_SOURCE_DIR is the unpacked source of Mbed TLS 4. "cmake --install" writes include/ and lib/ as the
# PHP extension reads them.

cmake_minimum_required(VERSION 3.22)

project(nethernet VERSION 0.1.0 DESCRIPTION "NetherNet transport for Minecraft: Bedrock Edition" LANGUAGES C)

set(NETHERNET_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
set(NETHERNET_MBEDTLS_SOURCE_DIR "" CACHE PATH "Unpacked source of Mbed TLS 4")

if(NOT EXISTS "${NETHERNET_MBEDTLS_SOURCE_DIR}/tf-psa-crypto/CMakeLists.txt")
    message(FATAL_ERROR "NETHERNET_MBEDTLS_SOURCE_DIR must be the unpacked source of a Mbed TLS 4 release")
endif()

if(WIN32)
    set(NETHERNET_PLATFORM_SUFFIX "win")
    set(NETHERNET_SYSTEM_LIBRARIES ws2_32 iphlpapi crypt32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(NETHERNET_PLATFORM_SUFFIX "unix")
    set(THREADS_PREFER_PTHREAD_FLAG ON)
    find_package(Threads REQUIRED)
    set(NETHERNET_SYSTEM_LIBRARIES Threads::Threads)
else()
    message(FATAL_ERROR "libnethernet supports Windows and Linux, not ${CMAKE_SYSTEM_NAME}")
endif()

function(nethernet_apply_compiler_settings target)
    set_target_properties(${target} PROPERTIES
        C_STANDARD 17
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF)

    if(MSVC)
        # C4324 reports the padding that alignas asks for on purpose.
        target_compile_options(${target} PRIVATE /W4 /utf-8 /sdl /we4013 /we4133 /wd4324)
        target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS WIN32_LEAN_AND_MEAN NOMINMAX)
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic
            -Wconversion -Wsign-conversion -Wshadow -Wundef -Wvla
            -Wstrict-prototypes -Wmissing-prototypes
            -Wcast-align -Wpointer-arith -Wformat=2 -Wimplicit-fallthrough -Wdouble-promotion
            -fstack-protector-strong)
        target_compile_definitions(${target} PRIVATE $<$<NOT:$<CONFIG:Debug>>:_FORTIFY_SOURCE=2>)
    endif()
endfunction()

# Adds NAME.c and its variant for this system, NAME_win.c or NAME_unix.c.
function(nethernet_add_platform_object target name)
    target_sources(${target} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/${name}.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/${name}_${NETHERNET_PLATFORM_SUFFIX}.c")
endfunction()

function(nethernet_add_objects target)
    foreach(name IN LISTS ARGN)
        target_sources(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/${name}")
    endforeach()
endfunction()

# Mbed TLS, static and with the configuration of libnethernet.
set(NETHERNET_MBEDTLS_CONFIG_DIR "${NETHERNET_ROOT}/src/security/crypto/mbedtls_config")

function(nethernet_add_mbedtls_config_include directory)
    get_property(targets DIRECTORY "${directory}" PROPERTY BUILDSYSTEM_TARGETS)

    foreach(target IN LISTS targets)
        get_target_property(type ${target} TYPE)

        if(type MATCHES "^(STATIC_LIBRARY|SHARED_LIBRARY|OBJECT_LIBRARY|MODULE_LIBRARY|EXECUTABLE)$")
            target_include_directories(${target} PRIVATE "${NETHERNET_MBEDTLS_CONFIG_DIR}")
        endif()
    endforeach()

    get_property(children DIRECTORY "${directory}" PROPERTY SUBDIRECTORIES)

    foreach(child IN LISTS children)
        nethernet_add_mbedtls_config_include("${child}")
    endforeach()
endfunction()

function(nethernet_add_mbedtls)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(CMAKE_POLICY_DEFAULT_CMP0126 NEW)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.10)
    set(TF_PSA_CRYPTO_USER_CONFIG_FILE "${NETHERNET_MBEDTLS_CONFIG_DIR}/tf_psa_crypto_user_config.h")
    set(ENABLE_TESTING OFF)
    set(ENABLE_PROGRAMS OFF)
    set(GEN_FILES OFF)
    set(MBEDTLS_FATAL_WARNINGS OFF)
    set(TF_PSA_CRYPTO_FATAL_WARNINGS OFF)
    set(USE_STATIC_MBEDTLS_LIBRARY ON)
    set(USE_SHARED_MBEDTLS_LIBRARY OFF)
    set(USE_STATIC_TF_PSA_CRYPTO_LIBRARY ON)
    set(USE_SHARED_TF_PSA_CRYPTO_LIBRARY OFF)
    set(DISABLE_PACKAGE_CONFIG_AND_INSTALL ON)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    add_subdirectory("${NETHERNET_MBEDTLS_SOURCE_DIR}" mbedtls EXCLUDE_FROM_ALL)

    # threading_alt.h is looked up by name from the TF-PSA-Crypto headers, so every Mbed TLS target and
    # every consumer of tfpsacrypto needs the configuration directory.
    nethernet_add_mbedtls_config_include("${NETHERNET_MBEDTLS_SOURCE_DIR}")
    target_include_directories(tfpsacrypto PUBLIC "${NETHERNET_MBEDTLS_CONFIG_DIR}")
endfunction()

nethernet_add_mbedtls()
add_subdirectory(src)

option(NETHERNET_BUILD_TESTS "Build the unit tests" OFF)

if(NETHERNET_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

install(TARGETS nethernet mbedtls mbedx509 tfpsacrypto ARCHIVE DESTINATION lib)
install(DIRECTORY include/ DESTINATION include)
