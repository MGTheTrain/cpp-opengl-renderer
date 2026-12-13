#!/usr/bin/env bash
# scripts/sonar-scan.sh
# Builds with coverage, runs the tests, uploads the analysis to SonarCloud and
# fails when the SonarCloud quality gate fails. Used locally and in CI.
#
# Coverage is only instrumented on Linux (modules/*/src/CMakeLists.txt), so run
# it in the Ubuntu devcontainer for meaningful numbers.
# Prerequisites: sonar-scanner, gcovr (pip install gcovr), xvfb on headless
# Linux, and SONAR_TOKEN in the environment.

set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${REPO_ROOT}/build/coverage"
COVERAGE_DIR="${REPO_ROOT}/coverage"

: "${SONAR_TOKEN:?SONAR_TOKEN is not set. Export it before running this script.}"
for tool in sonar-scanner gcovr; do
  command -v "$tool" >/dev/null || { echo "Error: $tool not found"; exit 1; }
done

cd "${REPO_ROOT}"

echo "Building with coverage..."
cmake --preset coverage
cmake --build --preset coverage --parallel

echo "Running tests..."
# GL tests need a display; without one they are skipped and coverage drops.
if [[ "$(uname)" == "Linux" && -z "${DISPLAY:-}" ]]; then
  xvfb-run -a ctest --preset coverage
else
  ctest --preset coverage
fi

echo "Generating coverage report..."
mkdir -p "${COVERAGE_DIR}"
gcovr \
  --root "${REPO_ROOT}" \
  --filter 'modules/' \
  --exclude '.*test.*' \
  --exclude-unreachable-branches \
  --exclude-throw-branches \
  --sonarqube "${COVERAGE_DIR}/sonarqube.xml" \
  "${BUILD_DIR}"

echo "Running SonarCloud analysis (waits for the quality gate)..."
sonar-scanner \
  -Dsonar.token="${SONAR_TOKEN}" \
  -Dsonar.cfamily.compile-commands="${BUILD_DIR}/compile_commands.json" \
  -Dsonar.coverageReportPaths="${COVERAGE_DIR}/sonarqube.xml" \
  -Dsonar.qualitygate.wait=true

echo "Quality gate passed. Details: https://sonarcloud.io/project/overview?id=MGTheTrain_cpp-opengl-renderer"
