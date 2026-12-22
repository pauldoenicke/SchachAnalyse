#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Tests .github/scripts/next-version.sh in its own repos in the temp folder.
set -euo pipefail

script=$(cd "$(dirname "$0")/../.." && pwd)/.github/scripts/next-version.sh
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT

# Independent of the machine's Git settings, such as hooks or signatures.
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null
export GIT_AUTHOR_NAME=Test GIT_AUTHOR_EMAIL=test@example.invalid
export GIT_COMMITTER_NAME=Test GIT_COMMITTER_EMAIL=test@example.invalid
error=0

# check <case> <expected version> <step>... A step "tag:v1.0.0" sets a tag,
# anything else is the title of a commit.
check() {
  local name=$1 expected=$2 repo result step
  shift 2
  repo=$(mktemp -d -p "$temp")
  git -C "$repo" init -q
  for step in "$@"; do
    case $step in
      tag:*) git -C "$repo" tag "${step#tag:}" ;;
      *) git -C "$repo" commit -q --allow-empty -m "$step" ;;
    esac
  done
  result=$(cd "$repo" && "$script") || result="exit code $?"
  if [[ $result == "$expected" ]]; then
    echo "ok: $name"
  else
    echo "FAILED: $name: expected '$expected', got '$result'"
    error=1
  fi
}

check "first feat" 0.1.0 "feat: a"
check "only docs without a tag" "" "docs: a"
check "only docs since the tag" "" "feat: a" tag:v0.1.0 "docs: b"
check "nothing since the tag" "" "feat: a" tag:v0.1.0
check "fix" 0.1.1 "feat: a" tag:v0.1.0 "fix: b"
check "perf with scope" 0.1.1 "feat: a" tag:v0.1.0 "perf(board): b"
check "feat beats fix" 0.2.0 "feat: a" tag:v0.1.1 "feat: b" "fix: c"
check "breaking before 1.0.0" 0.3.0 "feat: a" tag:v0.2.4 "feat!: b"
check "breaking after 1.0.0" 2.0.0 "feat: a" tag:v1.4.2 "fix(api)!: b"
check "pre-release does not count" 0.1.1 "feat: a" tag:v0.1.0 "fix: b" tag:v0.2.0-rc1
check "1.10 is newer than 1.9" 1.10.1 "feat: a" tag:v1.9.0 tag:v1.10.0 "fix: b"

exit $error
