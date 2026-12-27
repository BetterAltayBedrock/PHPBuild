/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file linkage.h
 * @brief Symbol visibility, result attributes and C++ linkage of the public API.
 */

#ifndef NETHERNET_LOG_LINKAGE_H
#define NETHERNET_LOG_LINKAGE_H

#ifdef NETHERNET_LOG_SHARED
#  ifdef _WIN32
#    ifdef NETHERNET_LOG_BUILDING_LIBRARY
#      define NETHERNET_LOG_API __declspec(dllexport)
#    else
#      define NETHERNET_LOG_API __declspec(dllimport)
#    endif
#  else
#    define NETHERNET_LOG_API __attribute__((visibility("default")))
#  endif
#else
#  define NETHERNET_LOG_API
#endif

#if defined(__cplusplus) && (__cplusplus >= 201703L || (defined(_MSVC_LANG) && _MSVC_LANG >= 201703L))
#  define NETHERNET_LOG_NODISCARD [[nodiscard]]
#elif defined(__clang__) || defined(__GNUC__)
#  define NETHERNET_LOG_NODISCARD __attribute__((warn_unused_result))
#elif defined(_MSC_VER)
#  include <sal.h>
#  define NETHERNET_LOG_NODISCARD _Check_return_
#else
#  define NETHERNET_LOG_NODISCARD
#endif

#ifdef __cplusplus
#  define NETHERNET_LOG_EXTERN_C_BEGIN extern "C" {
#  define NETHERNET_LOG_EXTERN_C_END   }
#else
#  define NETHERNET_LOG_EXTERN_C_BEGIN
#  define NETHERNET_LOG_EXTERN_C_END
#endif

#endif /* NETHERNET_LOG_LINKAGE_H */
