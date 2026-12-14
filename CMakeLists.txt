# The MIT License
#
# Copyright (c) 2024 MGTheTrain
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

# 3.19 for string(JSON)
cmake_minimum_required(VERSION 3.19)

# vcpkg.json is the single source of the project version. Read before
# project() so project(VERSION) sets PROJECT_VERSION{,_MAJOR,_MINOR,_PATCH}.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg.json" MGTT_MANIFEST)
string(JSON MGTT_VERSION GET "${MGTT_MANIFEST}" version-string)
if(NOT MGTT_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "No MAJOR.MINOR.PATCH version-string in vcpkg.json: '${MGTT_VERSION}'")
endif()

project(cpp-opengl-renderer VERSION ${MGTT_VERSION} LANGUAGES C CXX)

# Re-run configure when the manifest (and thus the version) changes.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg.json")

# Defaults for every target, including third-party code; our own targets
# additionally request cxx_std_17 via target_compile_features.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_LIB "Compile module source files for static libraries" ON)
option(BUILD_TEST "Compile source files for test executable and link compiled libraries" ON)
option(BUILD_APP "Compile source file of main executable and link compiled libraries" ON)
option(BUILD_PACKAGE "Build the package" OFF)
option(BUILD_WEB "Compile to js and wasm" OFF)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(CustomFunctions)

if(BUILD_TEST)
    enable_testing()
endif()

if(BUILD_WEB)
    include(WebDependencies)
endif()

add_subdirectory(modules)
add_subdirectory(apps)

if(BUILD_PACKAGE)
    set(PACKAGE_NAME "${PROJECT_NAME}")
    set(PACKAGING_INSTALL_PREFIX "/opt/mgtt/${PROJECT_NAME}")

    # Optional CI revision appended as a suffix (1.2.3-42). Not a CMake
    # "tweak": that is a numeric fourth component (1.2.3.42).
    set(REVISION_NUMBER "" CACHE STRING "Package revision appended to the version (CI)")
    set(MGTT_PACKAGE_VERSION "${PROJECT_VERSION}")
    if(NOT REVISION_NUMBER STREQUAL "")
        string(APPEND MGTT_PACKAGE_VERSION "-${REVISION_NUMBER}")
    endif()
    message(STATUS "Package version: ${MGTT_PACKAGE_VERSION}")

    include(Packing)
endif()
