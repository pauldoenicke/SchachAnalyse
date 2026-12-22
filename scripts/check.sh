#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Checks the scripts, builds the app and runs all tests, on a developer machine and in CI.
# Arguments are passed on to CMake. BUILD_DIR sets the build folder.
set -euo pipefail
cd "$(dirname "$0")/.."

# lint <tool> <argument>... Falls back to uv if the tool is not installed.
lint() {
  local tool=$1
  shift
  if command -v "$tool" > /dev/null; then
    "$tool" "$@"
  elif command -v uv > /dev/null; then
    uv tool run -q --from "$tool-py" "$tool" "$@"
  else
    echo "Skipped, not installed: $tool" >&2
  fi
}

lint shellcheck .github/scripts/*.sh .githooks/pre-push scripts/*.sh tests/scripts/*.sh
lint actionlint
tests/scripts/next-version-test.sh

build=${BUILD_DIR:-build}
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build "$build" --parallel
ctest --test-dir "$build" --parallel --output-on-failure --no-tests=error
