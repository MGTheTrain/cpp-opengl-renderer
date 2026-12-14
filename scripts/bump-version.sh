#!/bin/bash
# Sets the project version in vcpkg.json, the single source of truth
# (CMake, Sonar and Doxygen read it from there).
#   ./scripts/bump-version.sh 0.18.0
set -euo pipefail

NEW="${1:-}"
if [[ ! "${NEW}" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
  echo "Usage: $0 <major.minor.patch>" >&2
  exit 1
fi

MANIFEST="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/vcpkg.json"
OLD="$(sed -n 's/.*"version-string": *"\([^"]*\)".*/\1/p' "${MANIFEST}")"
sed -i.bak -E "s/(\"version-string\": *\")[^\"]*\"/\1${NEW}\"/" "${MANIFEST}"
rm "${MANIFEST}.bak"   # -i.bak works with both GNU and BSD (macOS) sed
echo "Version: ${OLD} -> ${NEW}"
