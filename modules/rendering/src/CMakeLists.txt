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

set(TARGET rendering)
project(${TARGET})

set(RENDERING_SRC
    external-tinygltf-impl.cpp
    opengl-shader.cpp
    gltf-scene-importer.cpp
    usd-scene-importer.cpp
    scene-uploader.cpp
    texture-manager.cpp
    model/aabb.cpp
    model/material.cpp
    model/mesh-primitive.cpp
    model/mesh.cpp
    model/node.cpp
    model/scene.cpp
    model/texture.cpp
)

add_library(${TARGET} STATIC ${RENDERING_SRC})

target_compile_features(${TARGET} PUBLIC cxx_std_17)
mgtt_disable_exceptions(${TARGET})

# PUBLIC: the rendering headers include each other and result.h
target_include_directories(${TARGET} PUBLIC
    ${PROJECT_SOURCE_DIR}/../include
    ${PROJECT_SOURCE_DIR}/../include/model
    ${PROJECT_SOURCE_DIR}/../../common/include
)

if(BUILD_WEB)
    set(WEB_THIRD_PARTY_FOLDER ${PROJECT_SOURCE_DIR}/../../../assets/web/third-party)

    # PUBLIC: glm is used in the public headers, and the tinygltf folder also
    # provides stb_image.h, which texture-manager.h includes.
    target_include_directories(${TARGET} PUBLIC
        ${WEB_THIRD_PARTY_FOLDER}/glm
        ${WEB_THIRD_PARTY_FOLDER}/tinygltf
    )
    # Link-time setting, applied to the executables that use this library.
    target_link_options(${TARGET} INTERFACE -sFULL_ES3=1)

    if(DEFINED TINYUSDZ_INSTALL_PREFIX)
        message(STATUS "TINYUSDZ_INSTALL_PREFIX = ${TINYUSDZ_INSTALL_PREFIX}")
        # Manually create the imported target since the generated config
        # uses vcpkg-relative paths that don't resolve in a standalone build
        if(EXISTS "${TINYUSDZ_INSTALL_PREFIX}/lib/libtinyusdz_static.a")
            add_library(tinyusdz::tinyusdz_static STATIC IMPORTED)
            set_target_properties(tinyusdz::tinyusdz_static PROPERTIES
                IMPORTED_LOCATION "${TINYUSDZ_INSTALL_PREFIX}/lib/libtinyusdz_static.a"
                INTERFACE_INCLUDE_DIRECTORIES "${TINYUSDZ_INSTALL_PREFIX}/include/tinyusdz"
            )
            # PRIVATE: tinyusdz is only used inside usd-scene-importer.cpp; a
            # static library still passes it on to the final link.
            target_link_libraries(${TARGET} PRIVATE tinyusdz::tinyusdz_static)
            message(STATUS "Using tinyusdz pre-built install for web build")
        else()
            message(STATUS "tinyusdz static lib not found at ${TINYUSDZ_INSTALL_PREFIX} — USD support disabled for web build")
        endif()
    else()
        message(STATUS "TINYUSDZ_INSTALL_PREFIX not set — USD support disabled for web build")
    endif()
else()
    find_package(OpenGL REQUIRED)
    find_package(GLEW   CONFIG REQUIRED)
    find_package(glm    CONFIG REQUIRED)
    find_package(Stb    REQUIRED)
    find_path(TINYGLTF_INCLUDE_DIR "tiny_gltf.h" REQUIRED)
    find_package(tinyusdz CONFIG QUIET)

    # stb_image.h is included by texture-manager.h (public);
    # tiny_gltf.h only by the .cpp files (private).
    target_include_directories(${TARGET} PUBLIC ${Stb_INCLUDE_DIR})
    target_include_directories(${TARGET} PRIVATE ${TINYGLTF_INCLUDE_DIR})

    # PUBLIC: GL/glew.h and glm appear in the public headers.
    target_link_libraries(${TARGET} PUBLIC
        OpenGL::GL
        GLEW::GLEW
        glm::glm-header-only
    )

    if(tinyusdz_FOUND)
        # PRIVATE: tinyusdz is only used inside usd-scene-importer.cpp; a
        # static library still passes it on to the final link.
        target_link_libraries(${TARGET} PRIVATE tinyusdz::tinyusdz_static)
        message(STATUS "Using tinyusdz via vcpkg")
    else()
        message(STATUS "tinyusdz not found — USD support disabled")
    endif()
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_options(${TARGET} PRIVATE --coverage)
    # The gcov runtime is needed when the consuming executable is linked
    target_link_options(${TARGET} INTERFACE --coverage)
endif()

    if(WIN32)
        # <windows.h> (pulled in transitively) defines min/max macros that break
        # std::numeric_limits<T>::max() and glm::min/max.
        target_compile_definitions(rendering PRIVATE NOMINMAX)
    endif()

install(TARGETS ${TARGET})
install(DIRECTORY ${PROJECT_SOURCE_DIR}/../include/
    DESTINATION include/rendering
    FILES_MATCHING PATTERN "*.h"
)
