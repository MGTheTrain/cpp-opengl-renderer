#!/usr/bin/env bash
set -euo pipefail

EMSDK_VERSION="4.0.20"   # pin; use the same version in the CI web job

export DEBIAN_FRONTEND=noninteractive
apt-get update
apt-get install -y --no-install-recommends \
    build-essential cmake ninja-build git curl zip unzip tar pkg-config \
    clang clang-format clang-tidy \
    libxmu-dev libxi-dev libgl-dev libxinerama-dev libxcursor-dev xorg-dev libglu1-mesa-dev \
    autoconf autoconf-archive automake libtool libltdl-dev \
    python3 python3-pip python3-venv \
    xvfb doxygen graphviz pre-commit

# vcpkg: the project's fork (submodule), not upstream
git config --global --add safe.directory "$PWD"
git submodule update --init third-party/vcpkg
./third-party/vcpkg/bootstrap-vcpkg.sh -disableMetrics

# Emscripten SDK (pinned)
rm -rf /opt/emsdk
git clone --depth 1 https://github.com/emscripten-core/emsdk.git /opt/emsdk
/opt/emsdk/emsdk install "${EMSDK_VERSION}"
/opt/emsdk/emsdk activate "${EMSDK_VERSION}"
echo 'source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1' >> ~/.bashrc

pip3 install --break-system-packages "cmake==4.5.*" cpplint

gcc --version | head -1 && cmake --version | head -1
