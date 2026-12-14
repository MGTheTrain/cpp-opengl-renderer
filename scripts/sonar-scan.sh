#!/usr/bin/env bash
# scripts/sonar-scan.sh
# Builds with coverage, runs the tests, uploads the analysis to SonarCloud and
# fails when the SonarCloud quality gate fails. Used locally and in CI.
#
#   ./scripts/sonar-scan.sh                  # coverage + SonarCloud upload
#   ./scripts/sonar-scan.sh --coverage-only  # coverage only, no upload
#
# Coverage is only instrumented on Linux (modules/*/src/CMakeLists.txt), so run
# it in the Ubuntu devcontainer for meaningful numbers.
# Prerequisites: gcovr (pip install gcovr), xvfb on headless Linux, and for the
# upload also sonar-scanner and SONAR_TOKEN in the environment.

set -euo pipefail

COVERAGE_ONLY=false
case "${1:-}" in
  --coverage-only) COVERAGE_ONLY=true ;;
  "") ;;
  *) echo "Usage: $0 [--coverage-only]"; exit 1 ;;
esac

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${REPO_ROOT}/build/coverage"
COVERAGE_DIR="${REPO_ROOT}/coverage"
VERSION="$(sed -n 's/.*"version-string": *"\([^"]*\)".*/\1/p' "${REPO_ROOT}/vcpkg.json")"

REQUIRED_TOOLS=(gcovr)
if [[ "${COVERAGE_ONLY}" == false ]]; then
  : "${SONAR_TOKEN:?SONAR_TOKEN is not set. Export it, or use --coverage-only.}"
  REQUIRED_TOOLS+=(sonar-scanner)
fi
for tool in "${REQUIRED_TOOLS[@]}"; do
  command -v "$tool" >/dev/null || { echo "Error: $tool not found"; exit 1; }
done

cd "${REPO_ROOT}"

echo "Building with coverage..."
cmake --preset coverage
cmake --build --preset coverage --parallel

echo "Running tests..."
# Stale counters from earlier runs would inflate the numbers.
find "${BUILD_DIR}" -name '*.gcda' -delete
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
  --html-details "${COVERAGE_DIR}/index.html" \
  --print-summary \
  "${BUILD_DIR}" | tee "${COVERAGE_DIR}/summary.txt"

if [[ "${COVERAGE_ONLY}" == true ]]; then
  echo "Coverage report: ${COVERAGE_DIR}/index.html (no SonarCloud upload)"
  exit 0
fi

echo "Running SonarCloud analysis (waits for the quality gate)..."
sonar-scanner \
  -Dsonar.token="${SONAR_TOKEN}" \
  -Dsonar.projectVersion="${VERSION}" \
  -Dsonar.cfamily.compile-commands="${BUILD_DIR}/compile_commands.json" \
  -Dsonar.coverageReportPaths="${COVERAGE_DIR}/sonarqube.xml" \
  -Dsonar.qualitygate.wait=true

echo "Quality gate passed. Details: https://sonarcloud.io/project/overview?id=MGTheTrain_cpp-opengl-renderer"
