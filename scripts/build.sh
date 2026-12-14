#!/bin/bash

set -euo pipefail

# A bare --parallel means "unlimited" for Makefiles; default to the core count.
JOBS="${CMAKE_BUILD_PARALLEL_LEVEL:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}"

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

REVISION_ARG=()
if [ -n "$RevisionNumber" ]; then
  REVISION_ARG=(-DREVISION_NUMBER="${RevisionNumber}")
fi

if [[ "$NoWebBuild" == true ]]; then
  Preset=$([ "$BuildType" = "Release" ] && echo release || echo debug)
  BuildTests=$([ "$NoTests" = false ] && echo ON || echo OFF)

  echo -e "$BLUE INFO: $NC Configuring preset '${Preset}' (tests: ${BuildTests})"
  cmake --preset "${Preset}" -DBUILD_TEST="${BuildTests}" ${REVISION_ARG[@]+"${REVISION_ARG[@]}"}
  cmake --build --preset "${Preset}" --parallel "${JOBS}"

  if [ "$NoTests" = false ]; then
    echo -e "$BLUE INFO: $NC Running tests"
    ctest --preset "${Preset}"
  fi

  echo -e "$BLUE INFO: $NC Build (${BuildType}) complete"

else
  # Checks for emcmake and skips itself if tinyusdz is already installed.
  ./scripts/build-tinyusdz-wasm.sh

  echo -e "$BLUE INFO: $NC Configuring web build (${BuildType})"
  emcmake cmake -B build/web \
    -DBUILD_LIB=ON -DBUILD_TEST=OFF -DBUILD_APP=ON -DBUILD_PACKAGE=ON -DBUILD_WEB=ON \
    -DCMAKE_BUILD_TYPE="${BuildType}" \
    -DTINYUSDZ_INSTALL_PREFIX="$(pwd)/build/web-deps/tinyusdz-install" \
    ${REVISION_ARG[@]+"${REVISION_ARG[@]}"} \
    .
  cmake --build build/web --parallel "${JOBS}"
  echo -e "$BLUE INFO: $NC Web build (${BuildType}) complete"
fi

cd "$currentDir"
echo -e "$BLUE INFO: $NC Success"
