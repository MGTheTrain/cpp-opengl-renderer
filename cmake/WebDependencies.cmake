# Header/source dependencies of the Emscripten build (the desktop build gets
# them from vcpkg). SOURCE_SUBDIR points to a folder that does not exist, so
# FetchContent only downloads them and adds nothing to the build.
include(FetchContent)

FetchContent_Declare(glm
  GIT_REPOSITORY https://github.com/g-truc/glm.git
  GIT_TAG        ab913bbdd0bd10462114a17bcb65cf5a368c1f32
  SOURCE_SUBDIR  do-not-build)

# Also provides stb_image.h, which texture-manager.h includes.
FetchContent_Declare(tinygltf
  GIT_REPOSITORY https://github.com/syoyo/tinygltf.git
  GIT_TAG        v3.0.0
  GIT_SHALLOW    TRUE
  SOURCE_SUBDIR  do-not-build)

FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG        40df3db1a2a0f034257efad3c817c7ead5930257
  SOURCE_SUBDIR  do-not-build)

FetchContent_MakeAvailable(glm tinygltf imgui)
