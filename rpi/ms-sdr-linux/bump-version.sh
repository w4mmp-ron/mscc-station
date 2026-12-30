#!/bin/sh
# Bump VERSION_MINOR in source/version.h by one; after 255 the next major starts (3.255 -> 4.0). Run by hand: make bump-version.
# Linux equivalent of Windows PreBuildEvent for Core version (CMD 0xB3).
set -e
ROOT=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
FILE="$ROOT/source/version.h"

if [ ! -f "$FILE" ]; then
    echo "bump-version: missing $FILE" >&2
    exit 1
fi

TMP="$FILE.tmp.$$"
OLD=$(awk '$1=="#define" && $2=="VERSION_MINOR" { print $3 + 0; exit }' "$FILE")
awk -v old="$OLD" '
  $1 == "#define" && $2 == "VERSION_MAJOR" && old >= 255 { $3 = $3 + 1 }
  $1 == "#define" && $2 == "VERSION_MINOR" { $3 = old >= 255 ? 0 : old + 1 }
  { print }
' "$FILE" > "$TMP"

MAJOR=$(awk '$1=="#define" && $2=="VERSION_MAJOR" { print $3; exit }' "$TMP")
MINOR=$(awk '$1=="#define" && $2=="VERSION_MINOR" { print $3; exit }' "$TMP")
mv "$TMP" "$FILE"
echo "ms-sdr: Core version bump -> ${MAJOR}.${MINOR}"
