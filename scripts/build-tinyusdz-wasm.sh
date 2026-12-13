#!/bin/bash
# Pre-builds tinyusdz for Emscripten into assets/web/third-party/tinyusdz-install.
# Skips the build if the install already exists (e.g. restored from the CI cache).
# CI keys that cache on this file, the tinyusdz submodule commit and the emsdk version,
# so changing the flags below invalidates it.

set -euo pipefail

if ! command -v emcmake >/dev/null 2>&1; then
  echo "emcmake not found: source the Emscripten SDK first, e.g. source <path>/emsdk_env.sh"
  exit 1
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TINYUSDZ_SRC="${ROOT}/assets/web/third-party/tinyusdz"
TINYUSDZ_INSTALL="${ROOT}/assets/web/third-party/tinyusdz-install"

BLUE='\033[0;34m'
NC='\033[0m'

if [ -f "${TINYUSDZ_INSTALL}/share/tinyusdz/tinyusdzConfig.cmake" ]; then
  echo -e "$BLUE INFO: $NC tinyusdz already pre-built, skipping"
  exit 0
fi

echo -e "$BLUE INFO: $NC Pre-building tinyusdz for Emscripten"
# Third-party code: silence its warnings (they flood CI logs) and
# force-include <cstdint>, which tinyusdz relies on arriving transitively.
emcmake cmake -S "${TINYUSDZ_SRC}" -B "${TINYUSDZ_SRC}/build-wasm" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_FLAGS="-w -include cstdint" \
  -DTINYUSDZ_BUILD_TESTS=OFF \
  -DTINYUSDZ_BUILD_EXAMPLES=OFF \
  -DTINYUSDZ_BUILD_BENCHMARKS=OFF \
  -DTINYUSDZ_WITH_OPENSUBDIV=OFF \
  -DTINYUSDZ_WITH_EXR=OFF \
  -DTINYUSDZ_WITH_AUDIO=OFF \
  -DTINYUSDZ_WITH_USDMTLX=OFF \
  -DTINYUSDZ_WITH_PXR_COMPAT_API=OFF \
  -DTINYUSDZ_PRODUCTION_BUILD=ON \
  -DBUILD_SHARED_LIBS=OFF \
  -DCMAKE_INSTALL_PREFIX="${TINYUSDZ_INSTALL}"
cmake --build "${TINYUSDZ_SRC}/build-wasm" --parallel
cmake --install "${TINYUSDZ_SRC}/build-wasm"
echo -e "$BLUE INFO: $NC tinyusdz pre-build complete"
