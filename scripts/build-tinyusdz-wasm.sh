#!/bin/bash
# Fetches tinyusdz at a pinned commit and pre-builds it for Emscripten into
# build/web-deps/tinyusdz-install.
# CI keys that cache on this file and the emsdk version, so changing the
# commit or the flags below invalidates it.

set -euo pipefail

if ! command -v emcmake >/dev/null 2>&1; then
  echo "emcmake not found: source the Emscripten SDK first, e.g. source <path>/emsdk_env.sh"
  exit 1
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TINYUSDZ_REPO="https://github.com/MGTheTrain/tinyusdz.git"
TINYUSDZ_COMMIT="5da189d1d7d8b2e31c8db17298cb48a13656e3a1"
DEPS_DIR="${ROOT}/build/web-deps"
TINYUSDZ_SRC="${DEPS_DIR}/tinyusdz"
TINYUSDZ_INSTALL="${DEPS_DIR}/tinyusdz-install"

BLUE='\033[0;34m'
NC='\033[0m'

if [ -f "${TINYUSDZ_INSTALL}/share/tinyusdz/tinyusdzConfig.cmake" ]; then
  echo -e "$BLUE INFO: $NC tinyusdz already pre-built, skipping"
  exit 0
fi

if [ ! -d "${TINYUSDZ_SRC}/.git" ]; then
  echo -e "$BLUE INFO: $NC Fetching tinyusdz ${TINYUSDZ_COMMIT:0:7}"
  git init -q "${TINYUSDZ_SRC}"
  git -C "${TINYUSDZ_SRC}" fetch -q --depth 1 "${TINYUSDZ_REPO}" "${TINYUSDZ_COMMIT}"
  git -C "${TINYUSDZ_SRC}" checkout -q FETCH_HEAD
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

# tinyusdz has very large translation units: limit parallel jobs to keep
# memory in check (override with CMAKE_BUILD_PARALLEL_LEVEL).
cmake --build "${TINYUSDZ_SRC}/build-wasm" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-2}"
cmake --install "${TINYUSDZ_SRC}/build-wasm"
echo -e "$BLUE INFO: $NC tinyusdz pre-build complete"
