#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Tests .github/scripts/next-version.sh in its own repos in the temp folder.
set -euo pipefail

skript=$(cd "$(dirname "$0")/../.." && pwd)/.github/scripts/next-version.sh
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT

# Independent of the machine's Git settings, such as hooks or signatures.
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null
export GIT_AUTHOR_NAME=Test GIT_AUTHOR_EMAIL=test@example.invalid
export GIT_COMMITTER_NAME=Test GIT_COMMITTER_EMAIL=test@example.invalid
fehler=0

# pruefe <case> <expected version> <step>... A step "tag:v1.0.0" sets a tag,
# anything else is the title of a commit.
pruefe() {
  local fall=$1 erwartet=$2 repo ergebnis schritt
  shift 2
  repo=$(mktemp -d -p "$temp")
  git -C "$repo" init -q
  for schritt in "$@"; do
    case $schritt in
      tag:*) git -C "$repo" tag "${schritt#tag:}" ;;
      *) git -C "$repo" commit -q --allow-empty -m "$schritt" ;;
    esac
  done
  ergebnis=$(cd "$repo" && "$skript") || ergebnis="Abbruch mit $?"
  if [[ $ergebnis == "$erwartet" ]]; then
    echo "ok: $fall"
  else
    echo "FEHLER: $fall: erwartet '$erwartet', bekommen '$ergebnis'"
    fehler=1
  fi
}

pruefe "erstes feat" 0.1.0 "feat: a"
pruefe "nur docs ohne Tag" "" "docs: a"
pruefe "nur docs seit dem Tag" "" "feat: a" tag:v0.1.0 "docs: b"
pruefe "nichts seit dem Tag" "" "feat: a" tag:v0.1.0
pruefe "fix" 0.1.1 "feat: a" tag:v0.1.0 "fix: b"
pruefe "perf mit Bereich" 0.1.1 "feat: a" tag:v0.1.0 "perf(brett): b"
pruefe "feat schlägt fix" 0.2.0 "feat: a" tag:v0.1.1 "feat: b" "fix: c"
pruefe "inkompatibel vor 1.0.0" 0.3.0 "feat: a" tag:v0.2.4 "feat!: b"
pruefe "inkompatibel nach 1.0.0" 2.0.0 "feat: a" tag:v1.4.2 "fix(api)!: b"
pruefe "Vorabversion zählt nicht" 0.1.1 "feat: a" tag:v0.1.0 "fix: b" tag:v0.2.0-rc1
pruefe "1.10 ist neuer als 1.9" 1.10.1 "feat: a" tag:v1.9.0 tag:v1.10.0 "fix: b"

exit $fehler
