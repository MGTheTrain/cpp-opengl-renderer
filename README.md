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
- [x] CMake + vcpkg cross-platform build system with CMake presets and a Makefile entry point
- [x] CI workflows for cross-platform compilation and continuous testing with versioned packages
- [x] CPack packaging for Linux (DEB, TGZ, ZIP), macOS (TGZ, ZIP), Windows (ZIP) and Web (ZIP)
- [x] Web port via Emscripten
- [ ] PBR fragment shader with switchable `fragmentColor` for inspecting intermediate outputs *(optional)*
- [x] USD scene loading *(optional)*
- [ ] Skeletal animation *(optional)*
- [ ] Mobile support via JNI (Kotlin) and Swift native interface *(optional)*

## Prerequisites

- CMake ≥ 3.25 (for `CMakePresets.json`; the project itself requires ≥ 3.19)
- GNU Make on macOS / Linux (preinstalled with Xcode Command Line Tools / `build-essential`)
- vcpkg via the `third-party/vcpkg` submodule: `make bootstrap`
- More glTF test scenes (optional): [Khronos glTF-Sample-Assets](https://github.com/KhronosGroup/glTF-Sample-Assets), open them in the viewer via the file dialog
- For web builds: [Emscripten SDK](https://github.com/emscripten-core/emsdk) 4.0.20 (pinned, see `.devcontainer/scripts/install-dependencies.sh`)

### Devcontainer

`.devcontainer/ubuntu26.04-devel` matches the Ubuntu CI runner (GCC 15, CMake 4.5, same clang-tidy)
and has all tools preinstalled (vcpkg, Emscripten, pre-commit, Xvfb, gcovr). Use it to reproduce CI
failures locally. `.devcontainer/debian12-devel` is available for general development.

> **Switching between host and devcontainer:** the repo folder (including
> `third-party/vcpkg/vcpkg` and `build/`) is shared with the container. The vcpkg
> executable and the CMake caches are platform-specific, so after switching run:
> ```sh
> make bootstrap
> make clean
> ```
> Symptom if you forget: `vcpkg install failed` followed by "CMAKE_C_COMPILER not set".

## Getting Started

### Make (macOS / Linux)

The `Makefile` is the single entry point used locally and in CI. It wraps the CMake presets
and the scripts in `scripts/`. Run `make help` for all targets.

```sh
make bootstrap                    # init + bootstrap vcpkg (once, and after host/container switch)
make debug                        # debug build + tests
make release                      # release build
make test PRESET=release          # build + tests for any preset
make package                      # release packages into packages/
make package REVISION=alpha-1     # versioned package suffix
make clean                        # remove preset build dirs (keeps vcpkg_installed)
```

On headless Linux (CI, devcontainer) the test targets run under `xvfb-run` automatically.
Without a display and without Xvfb, the GL tests are skipped, not run.

### CMake presets (all platforms)

Builds go to `build/<preset>/`; vcpkg dependencies are shared in `build/vcpkg_installed/`.

| Preset | Purpose |
|--------|---------|
| `debug` | Apps + tests, Debug |
| `release` | Apps + packaging (+ tests), Release |
| `tidy` | Compilation database for clang-tidy (no tests) |
| `coverage` | Tests with coverage instrumentation (Linux) |
| `asan` | Tests with AddressSanitizer + UBSan (Linux) |

Without Make, the presets can be used directly:

```sh
cmake --preset debug   && cmake --build --preset debug   && ctest --preset debug
cmake --preset release && cmake --build --preset release && ctest --preset release
```

Versioned package suffix: `cmake --preset release -DREVISION_NUMBER=alpha-1`

### Web build

```sh
source <path-to-emsdk>/emsdk_env.sh
make web                          # Emscripten release build into build/web
make web-package                  # package an existing web build into packages/
# Copy build artifacts (.js, .wasm, .data) from build/web to assets/web/html-js-wasm
# Start the nginx dev container in .devcontainer/nginx, copy artifacts to /usr/share/nginx/html
# Open http://localhost:8090/rotating_textured_cube.html or http://localhost:8090/opengl_viewer.html
```

`make web` calls `scripts/build.sh -WebBuild -Release`, which also pre-builds tinyusdz for Emscripten.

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

All checks below run automatically in CI on every pull request and push to main, via the same Make targets.

**pre-commit** (formatting and linting, no build required). clang-format uses `.clang-format`
(Google style), so editors and the hook agree:
```sh
pip install pre-commit
pre-commit install          # run the hooks on every commit
make lint                   # all hooks on all files
```

**clang-tidy** (static analysis). Run it in the Ubuntu devcontainer to get the same clang-tidy version as CI:
```sh
make tidy                   # all non-test sources

# Changed files only (faster during development, after `make configure PRESET=tidy`)
git diff --name-only HEAD | grep '\.cpp$' | grep -v '/test/' \
  | xargs clang-tidy -p build/tidy --config-file=.clang-tidy
```

**ASan + UBSan** (memory errors, leaks and undefined behavior in the test binaries, Linux):
```sh
make asan
```
Known third-party leaks (Xlib/Mesa allocations at GLFW startup) are suppressed via `asan-suppressions.txt`.

**Coverage and SonarCloud** (coverage, semantic and security analysis, quality gate).
Coverage is only instrumented on Linux, so run both in the devcontainer:
```sh
make coverage               # local report in coverage/index.html, no upload (needs gcovr)

export SONAR_TOKEN=<your-token>
make sonar                  # coverage + upload + quality gate (also needs sonar-scanner)
```
Open the report with `open coverage/index.html` from a macOS host (the repo folder is shared)
or `xdg-open coverage/index.html` on Linux. The local report shows overall coverage; the quality
gate checks coverage of *new code*, which only SonarCloud computes.
`make sonar` fails if the quality gate fails. Results: [sonarcloud.io](https://sonarcloud.io/project/overview?id=MGTheTrain_cpp-opengl-renderer).

**CodeQL** (security analysis): results are published to the GitHub Security tab.

**Doxygen** (API documentation with call graphs and source browsing):
```sh
# Prerequisites
brew install doxygen graphviz           # macOS
sudo apt-get install doxygen graphviz   # Linux

make docs

# Open in browser
open docs/doxygen/html/index.html       # macOS
xdg-open docs/doxygen/html/index.html   # Linux
```

## Releases

Prebuilt packages for Linux, macOS, Windows and the web are attached to each [GitHub Release](https://github.com/MGTheTrain/cpp-opengl-renderer/releases). Each package carries a signed build provenance attestation; see [Verifying Packages](./docs/release.md#verifying-packages).
How versions are numbered and how to create a release: [release.md](./docs/release.md).

## Apps

| App | Description |
|-----|-------------|
| [opengl-viewer](./apps/opengl-viewer) | Full PBR viewer with IBL and ImGui settings panel |
| [rotating-textured-cube](./apps/rotating-textured-cube) | Minimal textured cube demo |
