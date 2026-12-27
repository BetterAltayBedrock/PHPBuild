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
# Library targets: the object library shared with the tests and the static or shared library.
#
# Author: https://github.com/BetterAltayBedrock by JoseLuisHD

add_library(nethernet_objects OBJECT)
target_include_directories(nethernet_objects
    PUBLIC "${NETHERNET_ROOT}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(nethernet_objects PUBLIC NETHERNET_BUILDING_LIBRARY)
target_link_libraries(nethernet_objects PUBLIC mbedtls mbedx509 tfpsacrypto ${NETHERNET_SYSTEM_LIBRARIES})
set_target_properties(nethernet_objects PROPERTIES POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)
nethernet_apply_compiler_settings(nethernet_objects)

# In dependency order: a group uses only the ones before it.
add_subdirectory(core)
add_subdirectory(platform)
add_subdirectory(security)
add_subdirectory(transport)
add_subdirectory(web)
add_subdirectory(signaling)
add_subdirectory(api)

add_library(nethernet STATIC $<TARGET_OBJECTS:nethernet_objects>)
target_include_directories(nethernet PUBLIC "${NETHERNET_ROOT}/include")
target_link_libraries(nethernet PRIVATE mbedtls mbedx509 tfpsacrypto PUBLIC ${NETHERNET_SYSTEM_LIBRARIES})
