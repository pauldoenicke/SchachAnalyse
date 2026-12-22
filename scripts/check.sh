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
options=(-DCMAKE_BUILD_TYPE=Release)
if [[ $(uname) == Linux ]]; then
  # Older standard libraries, as in CI, include this header everywhere. Its functions, such as
  # link(), then collide with names of ours.
  options+=("-DCMAKE_CXX_FLAGS=-include unistd.h")
fi
if command -v node > /dev/null; then
  options+=(-DSTOCKFISH_WEB_TEST=lite)
else
  echo "Skipped, Node.js is not installed: test of the browser engine" >&2
fi
cmake -S . -B "$build" "${options[@]}" "$@"
# With Makefiles, no number means no limit. Dozens of compilers at once then use up all memory.
jobs=${CMAKE_BUILD_PARALLEL_LEVEL:-$(nproc 2> /dev/null || getconf _NPROCESSORS_ONLN)}
cmake --build "$build" --parallel "$jobs"
ctest --test-dir "$build" --parallel "$jobs" --output-on-failure --no-tests=error
