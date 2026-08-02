#!/usr/bin/env bash
set -euo pipefail

preset="${1:-macos-release}"

cmake --preset "${preset}"
cmake --build --preset "${preset}"
ctest --preset "${preset}"
