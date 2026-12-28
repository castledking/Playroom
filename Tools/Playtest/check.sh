#!/bin/sh
# Pass the CMake playtest binary. Use xvfb-run outside this script on headless Linux.
set -eu
app=$(realpath "${1:?Pass the path to the playtest executable}")
here=$(dirname "$(realpath "$0")")
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
cd "$scratch"
"$app" --script "$here/Walkthrough.txt"
"$app" --script "$here/Restore.txt"
printf '%s\n' 'Playroom input, rendering and restart checks passed.'
