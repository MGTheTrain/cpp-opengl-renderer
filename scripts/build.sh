#!/bin/bash

set -euo pipefail

NoTests=true
NoWebBuild=true
BuildType="Debug"
RevisionNumber=""

while [ "$#" -gt 0 ]; do
  case "$1" in
    -CMakeToolchainFile)
      # Kept for backwards compatibility; CMakePresets.json defines the toolchain.
      shift 2
      ;;
    -RunTests)
      NoTests=false
      shift
      ;;
    -WebBuild)
      NoWebBuild=false
      shift
      ;;
    -Release)
      BuildType="Release"
      shift
      ;;
    -RevisionNumber)
      RevisionNumber="$2"
      shift 2
      ;;
    -h|--help)
      echo "Usage: $0 [-WebBuild] [-RunTests] [-Release] [-RevisionNumber <rev>] [-h|--help]"
      exit 0
      ;;
    *)
      echo "Unknown argument: $1"
      exit 1
      ;;
  esac
done

currentDir=$(pwd)
cd "$currentDir/.."

BLUE='\033[0;34m'
NC='\033[0m'

REVISION_ARG=""
if [ -n "$RevisionNumber" ]; then
  REVISION_ARG="-DREVISION_NUMBER=${RevisionNumber}"
fi

if [[ "$NoWebBuild" == true ]]; then
  Preset=$([ "$BuildType" = "Release" ] && echo release || echo debug)
  BuildTests=$([ "$NoTests" = false ] && echo ON || echo OFF)

  echo -e "$BLUE INFO: $NC Configuring preset '${Preset}' (tests: ${BuildTests})"
  cmake --preset "${Preset}" -DBUILD_TEST="${BuildTests}" ${REVISION_ARG}
  cmake --build --preset "${Preset}" --parallel

  if [ "$NoTests" = false ]; then
    echo -e "$BLUE INFO: $NC Running tests"
    ctest --preset "${Preset}"
  fi

  echo -e "$BLUE INFO: $NC Build (${BuildType}) complete"

else
  if ! command -v emcmake >/dev/null 2>&1; then
    echo "emcmake not found: source the Emscripten SDK first, e.g. source <path>/emsdk_env.sh"
    exit 1
  fi
  echo "Note: tinyusdz will be pre-built and installed for Emscripten"

  TINYUSDZ_SRC=${currentDir}/../assets/web/third-party/tinyusdz
  TINYUSDZ_INSTALL=${currentDir}/../assets/web/third-party/tinyusdz-install

  if [ ! -f "${TINYUSDZ_INSTALL}/share/tinyusdz/tinyusdzConfig.cmake" ]; then
    echo -e "$BLUE INFO: $NC Pre-building tinyusdz for Emscripten"
    mkdir -p "${TINYUSDZ_INSTALL}"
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
  else
    echo -e "$BLUE INFO: $NC tinyusdz already pre-built, skipping"
  fi

  echo -e "$BLUE INFO: $NC Configuring web build (${BuildType})"
  emcmake cmake -B build/web \
    -DBUILD_LIB=ON -DBUILD_TEST=OFF -DBUILD_APP=ON -DBUILD_PACKAGE=ON -DBUILD_WEB=ON \
    -DCMAKE_BUILD_TYPE="${BuildType}" \
    -DTINYUSDZ_INSTALL_PREFIX="${TINYUSDZ_INSTALL}" \
    ${REVISION_ARG} \
    .
  cmake --build build/web --parallel
  echo -e "$BLUE INFO: $NC Web build (${BuildType}) complete"
fi

cd "$currentDir"
echo -e "$BLUE INFO: $NC Success"
