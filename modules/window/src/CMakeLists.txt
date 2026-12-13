# The MIT License
#
# Copyright (c) 2026 MGTheTrain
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

# 3.13 for target_link_options
cmake_minimum_required(VERSION 3.13)

set(TARGET window)
project(${TARGET})

add_library(${TARGET} STATIC glfw-context.cpp glfw-window.cpp)

target_compile_features(${TARGET} PUBLIC cxx_std_17)

# PUBLIC: the window headers include result.h
target_include_directories(${TARGET} PUBLIC
    ${PROJECT_SOURCE_DIR}/../include
    ${PROJECT_SOURCE_DIR}/../../common/include
)

if(BUILD_WEB)
    # -sKEY=VALUE without a space is one token, so it is safe in target_*
    # commands. Only settings that matter at compile time belong here.
    # Link-time settings (WASM, TOTAL_MEMORY, ASSERTIONS, SAFE_HEAP,
    # NO_EXIT_RUNTIME, ...) are ignored when compiling a static library and
    # must be set on the final executable instead.
    # Keep -fwasm-exceptions consistent across all modules while any of them
    # still throws.
    target_compile_options(${TARGET} PUBLIC -sUSE_GLFW=3 -fwasm-exceptions)
    target_link_options(${TARGET} INTERFACE -sUSE_GLFW=3 -fwasm-exceptions)
else()
    find_package(glfw3 CONFIG REQUIRED)
    target_link_libraries(${TARGET} PUBLIC glfw)
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_options(${TARGET} PRIVATE --coverage)
    # The gcov runtime is needed when the consuming executable is linked
    target_link_options(${TARGET} INTERFACE --coverage)
endif()

install(TARGETS ${TARGET})
install(DIRECTORY ${PROJECT_SOURCE_DIR}/../include/
    DESTINATION include/window
    FILES_MATCHING PATTERN "*.h"
)
