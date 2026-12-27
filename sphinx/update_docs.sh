#!/usr/bin/env bash
# Build locally from the maintained RST files. Publish separately.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p NOTES/sphinx docs
export TMPDIR="$PWD/NOTES/sphinx"
stage=$(mktemp -d "$TMPDIR/site.XXXXXXXX")
"${PYTHON:-python3}" -m sphinx -W --keep-going -b html -d "$stage/doctrees" sphinx "$stage/html"
cp -R "$stage/html/"* "$stage/html/.nojekyll" docs/
printf 'Updated %s/docs/index.html\n' "$PWD"
