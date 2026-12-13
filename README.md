# cpp-opengl-renderer

## Summary

A cross-platform C++ OpenGL renderer supporting glTF and USD scene loading with a PBR metal-roughness shader pipeline.

## Features

- [x] Compilation on macOS, Ubuntu 26.04, Debian 12, Windows 11
- [x] glTF scene loading via tinygltf
- [x] PBR shader pipeline (metal-roughness workflow)
- [x] Image-based lighting (IBL) with equirectangular HDR environment maps
- [x] ImGui settings panel (sliders, checkboxes, native file dialog for scene selection)
- [x] GoogleTest coverage for module structs and classes
- [x] CMake + vcpkg cross-platform build system with CMake presets
- [x] CI workflows for cross-platform compilation and continuous testing with versioned packages
- [x] CPack packaging for Linux (DEB, TGZ, ZIP), macOS (TGZ, ZIP), Windows (ZIP) and Web (TGZ)
- [x] Web port via Emscripten
- [ ] PBR fragment shader with switchable `fragmentColor` for inspecting intermediate outputs *(optional)*
- [x] USD scene loading *(optional)*
- [ ] Skeletal animation *(optional)*
- [ ] Mobile support via JNI (Kotlin) and Swift native interface *(optional)*

## Prerequisites

- CMake ≥ 3.25 (for `CMakePresets.json`; the project itself requires ≥ 3.13)
- vcpkg (bootstrapped via the `third-party/vcpkg` submodule): `git submodule update --init third-party/vcpkg`
- For glTF sample scenes: `git submodule update --init assets/scenes/glTF-Sample-Models`
- For web builds: [Emscripten SDK](https://github.com/emscripten-core/emsdk) 4.0.20 (pinned, see `.devcontainer/scripts/install-dependencies.sh`)

### Devcontainer

`.devcontainer/ubuntu26.04-devel` matches the Ubuntu CI runner (GCC 15, CMake 4.5, same clang-tidy)
and has all tools preinstalled (vcpkg, Emscripten, pre-commit, Xvfb, gcovr). Use it to reproduce CI
failures locally. `.devcontainer/debian12-devel` is available for general development.

> **Switching between host and devcontainer:** the repo folder (including
> `third-party/vcpkg/vcpkg` and `build/`) is shared with the container. The vcpkg
> executable and the CMake caches are platform-specific, so after switching run:
> ```sh
> third-party/vcpkg/bootstrap-vcpkg.sh -disableMetrics
> rm -rf build/<preset>
> ```
> Symptom if you forget: `vcpkg install failed` followed by "CMAKE_C_COMPILER not set".

## Getting Started

### CMake presets (all platforms)

Builds go to `build/<preset>/`; vcpkg dependencies are shared in `build/vcpkg_installed/`.

| Preset | Purpose |
|--------|---------|
| `debug` | Apps + tests, Debug |
| `release` | Apps + packaging (+ tests), Release |
| `tidy` | Compilation database for clang-tidy (no tests) |
| `coverage` | Tests with coverage instrumentation (Linux) |
| `asan` | Tests with AddressSanitizer + UBSan (Linux) |

```sh
cmake --preset debug   && cmake --build --preset debug   && ctest --preset debug
cmake --preset release && cmake --build --preset release && ctest --preset release
```

On headless Linux (e.g. the devcontainer), run tests with `xvfb-run -a ctest --preset <name>`;
without a display the GL tests are skipped, not run.

Versioned package suffix: `cmake --preset release -DREVISION_NUMBER=alpha-1`

### macOS / Linux via script

`scripts/build.sh` wraps the presets and adds the web build:

```sh
cd scripts/
./build.sh -Release                              # release preset
./build.sh -RunTests                             # debug preset + tests
xvfb-run -a ./build.sh -RunTests                 # headless Linux
./build.sh -Release -RevisionNumber alpha-1      # versioned package suffix
```

**Web build:**
```sh
cd scripts/
source <path-to-emsdk>/emsdk_env.sh
./build.sh -WebBuild            # add -Release for an optimized build
# Copy build artifacts (.js, .wasm, .data) from build/web to assets/web/html-js-wasm
# Start the nginx dev container in .devcontainer/nginx, copy artifacts to /usr/share/nginx/html
# Open http://localhost:8090/rotating_textured_cube.html or http://localhost:8090/opengl_viewer.html
```

**Packaging:**
```sh
cpack --config build/release/CPackConfig.cmake -G DEB   # Linux
cpack --config build/release/CPackConfig.cmake -G TGZ   # Linux / macOS
cpack --config build/release/CPackConfig.cmake -G ZIP   # Linux / macOS
cpack --config build/web/CPackConfig.cmake -G TGZ       # Web
```

### Windows

```powershell
cmake --preset release
cmake --build --preset release
ctest --preset release
cpack --config build\release\CPackConfig.cmake -C Release -G ZIP
```

Or via script:
```powershell
cd scripts\
.\build.ps1 -Release
.\build.ps1 -RunTests
.\build.ps1 -Release -RevisionNumber alpha-1
```

## Code Quality

All checks below run automatically in CI on every pull request and push to main.

**pre-commit** (formatting and linting, no build required). clang-format uses `.clang-format`
(Google style), so editors and the hook agree:
```sh
pip install pre-commit
pre-commit install          # run the hooks on every commit
pre-commit run --all-files
```

**clang-tidy** (static analysis). Run it in the Ubuntu devcontainer to get the same clang-tidy version as CI:
```sh
cmake --preset tidy

# All files
find modules apps -name '*.cpp' -not -path '*/test/*' \
  | xargs -P"$(nproc)" clang-tidy -p build/tidy --config-file=.clang-tidy

# Changed files only (faster during development)
git diff --name-only HEAD | grep '\.cpp$' | grep -v '/test/' \
  | xargs clang-tidy -p build/tidy --config-file=.clang-tidy
```

**ASan + UBSan** (memory errors, leaks and undefined behavior in the test binaries, Linux):
```sh
cmake --preset asan && cmake --build --preset asan
xvfb-run -a ctest --preset asan
```
Known third-party leaks (Xlib/Mesa allocations at GLFW startup) are suppressed via `asan-suppressions.txt`.

**SonarCloud** (semantic and security analysis, coverage and quality gate). The same script runs in CI.
Coverage is only instrumented on Linux, so run it in the devcontainer:
```sh
export SONAR_TOKEN=<your-token>
./scripts/sonar-scan.sh     # needs sonar-scanner, gcovr and (headless) xvfb
```
The script fails if the SonarCloud quality gate fails. Results: [sonarcloud.io](https://sonarcloud.io/project/overview?id=MGTheTrain_cpp-opengl-renderer).

**CodeQL** (security analysis): results are published to the GitHub Security tab.

**Doxygen** (API documentation with call graphs and source browsing):
```sh
# Prerequisites
brew install doxygen graphviz           # macOS
sudo apt-get install doxygen graphviz   # Linux

# Generate from repo root
doxygen Doxyfile

# Open in browser
open docs/doxygen/html/index.html       # macOS
xdg-open docs/doxygen/html/index.html   # Linux
```

## Apps

| App | Description |
|-----|-------------|
| [opengl-viewer](./apps/opengl-viewer) | Full PBR viewer with IBL and ImGui settings panel |
| [rotating-textured-cube](./apps/rotating-textured-cube) | Minimal textured cube demo |
