/*
 * Copyright 2026 https://github.com/BetterAltayBedrock by JoseLuisHD
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/**
 * @file linkage.h
 * @brief Symbol visibility, result-checking and C++ linkage macros used by every public header.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_LINKAGE_H
#define NETHERNET_LINKAGE_H

/**
 * @def NETHERNET_API
 * @brief Marks a function exported from the shared library build.
 */
#ifdef NETHERNET_SHARED
#  if defined(_WIN32)
#    if defined(NETHERNET_BUILDING_LIBRARY)
#      define NETHERNET_API __declspec(dllexport)
#    else
#      define NETHERNET_API __declspec(dllimport)
#    endif
#  else
#    define NETHERNET_API __attribute__((visibility("default")))
#  endif
#else
#  define NETHERNET_API
#endif

/**
 * @def NETHERNET_NODISCARD
 * @brief Marks a function whose result must be checked by the caller.
 */
#if defined(__cplusplus) && __cplusplus >= 201703L
#  define NETHERNET_NODISCARD [[nodiscard]]
#elif defined(__GNUC__) || defined(__clang__)
#  define NETHERNET_NODISCARD __attribute__((warn_unused_result))
#elif defined(_MSC_VER)
#  include <sal.h>
#  define NETHERNET_NODISCARD _Check_return_
#else
#  define NETHERNET_NODISCARD
#endif

/**
 * @def NETHERNET_EXTERN_C_BEGIN
 * @brief Opens a C linkage block when the header is compiled as C++.
 */
#ifdef __cplusplus
#  define NETHERNET_EXTERN_C_BEGIN extern "C" {
#  define NETHERNET_EXTERN_C_END   }
#else
#  define NETHERNET_EXTERN_C_BEGIN
#  define NETHERNET_EXTERN_C_END
#endif

#endif /* NETHERNET_LINKAGE_H */
