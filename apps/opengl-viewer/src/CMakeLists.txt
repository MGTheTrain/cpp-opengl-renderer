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

cmake_minimum_required(VERSION 3.13)

set(TARGET opengl_viewer)
project(${TARGET})

add_executable(${TARGET} opengl-viewer.cpp)

target_compile_definitions(${TARGET} PRIVATE MGTT_OPENGL_VIEWER)
target_compile_features(${TARGET} PRIVATE cxx_std_17)
# Same error model as the libraries: Result instead of exceptions.
mgtt_disable_exceptions(${TARGET})

# window and rendering provide their own (and common's) include paths.
target_link_libraries(${TARGET} PRIVATE window rendering)
target_include_directories(${TARGET} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../include)

set(ASSETS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../../assets)

if(BUILD_WEB)
    set(WEB_THIRD_PARTY_FOLDER ${ASSETS_DIR}/web/third-party)

    target_sources(${TARGET} PRIVATE
        ${WEB_THIRD_PARTY_FOLDER}/imgui/backends/imgui_impl_glfw.cpp
        ${WEB_THIRD_PARTY_FOLDER}/imgui/backends/imgui_impl_opengl3.cpp
        ${WEB_THIRD_PARTY_FOLDER}/imgui/imgui_widgets.cpp
        ${WEB_THIRD_PARTY_FOLDER}/imgui/imgui.cpp
        ${WEB_THIRD_PARTY_FOLDER}/imgui/imgui_tables.cpp
        ${WEB_THIRD_PARTY_FOLDER}/imgui/imgui_demo.cpp
        ${WEB_THIRD_PARTY_FOLDER}/imgui/imgui_draw.cpp
    )
    target_include_directories(${TARGET} PRIVATE
        ${WEB_THIRD_PARTY_FOLDER}/imgui
        ${WEB_THIRD_PARTY_FOLDER}/imgui/backends
    )

    # Link-time Emscripten settings live on the executable. "SHELL:" keeps
    # option/value pairs together; "src@dst" places the assets at /assets in
    # the virtual file system regardless of the build directory.
    # USE_GLFW and FULL_ES3 come from the window and rendering targets.
    target_link_options(${TARGET} PRIVATE
        -sWASM=1
        -sASSERTIONS=2
        -sSAFE_HEAP=1
        -sNO_EXIT_RUNTIME=1
        -sTOTAL_MEMORY=1024MB
        "SHELL:--preload-file ${ASSETS_DIR}/scenes/water-bottle@/assets/scenes/water-bottle"
        "SHELL:--preload-file ${ASSETS_DIR}/scenes/texture-cat@/assets/scenes/texture-cat"
        "SHELL:--preload-file ${ASSETS_DIR}/shader@/assets/shader"
        "SHELL:--preload-file ${ASSETS_DIR}/texture@/assets/texture"
    )
else()
    find_package(IMGUI CONFIG REQUIRED)
    find_package(nfd   CONFIG REQUIRED)

    target_link_libraries(${TARGET} PRIVATE imgui::imgui nfd::nfd)

    if(WIN32)
        set(ASSETS_DESTINATION ${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_BUILD_TYPE}/assets/)
    else()
        set(ASSETS_DESTINATION ${CMAKE_CURRENT_BINARY_DIR}/assets/)
    endif()
    file(COPY ${ASSETS_DIR}/
        DESTINATION ${ASSETS_DESTINATION}
        PATTERN "glTF-Sample-Models" EXCLUDE
        PATTERN ".git" EXCLUDE)
endif()

install(TARGETS ${TARGET})
