#!/usr/bin/env bash
# Gibt die nächste Version (ohne "v") aus den Conventional Commits seit dem letzten Tag aus.
# Leere Ausgabe: Es gibt nichts zu veröffentlichen.
set -euo pipefail

# Nur vollständige Versionen vX.Y.Z zählen, keine Vorabversionen.
tags=$(git tag --merged HEAD --sort=-v:refname)
last=$(grep -m1 -E '^v[0-9]+\.[0-9]+\.[0-9]+$' <<<"$tags" || true)
subjects=$(git log --format=%s "${last:+$last..}HEAD")

if grep -qE '^[a-z]+(\([^)]*\))?!:' <<<"$subjects"; then
  bump="major"
elif grep -qE '^feat(\([^)]*\))?:' <<<"$subjects"; then
  bump="minor"
elif grep -qE '^(fix|perf)(\([^)]*\))?:' <<<"$subjects"; then
  bump="patch"
else
  exit 0
fi

if [[ -z $last ]]; then
  echo 0.1.0
  exit 0
fi

IFS=. read -r major minor patch <<<"${last#v}"
# Vor 1.0.0 erhöht eine inkompatible Änderung nur die Minor-Version.
if [[ $bump == major && $major == 0 ]]; then bump="minor"; fi
case $bump in
  major) echo "$((major + 1)).0.0" ;;
  minor) echo "$major.$((minor + 1)).0" ;;
  patch) echo "$major.$minor.$((patch + 1))" ;;
esac
