#!/bin/bash
# Compile the real Pi server sources into $OUT/{ms,rx,tx}. Never writes to the source tree,
# never links or runs a server.
set -u
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd)
OUT=${OUT:-/tmp/mscc-core-tests}
CC1="gcc -O1 -g -w -std=gnu17 -D__linux__"
build() {  # tag  dir  srcdir  extra flags
    mkdir -p "$OUT/$1"; cd "$ROOT/rpi/$2" || exit 1
    local newest; newest=$(ls -t $3/*.h | head -1)
    for f in $3/*.c; do
        o="$OUT/$1/$(basename "$f" .c).o"
        if [ ! -f "$o" ] || [ "$f" -nt "$o" ] || [ "$newest" -nt "$o" ]; then echo "$f $o"; fi
    done | xargs -r -P "$(nproc)" -L1 sh -c "$CC1 -iquote $3 $4 -c \$0 -o \$1 || exit 255" || exit 1
}
build ms ms-sdr-linux source "" &
build rx SDRcore-recv-linux sources "-DRON -fcommon" &
build tx SDRcore-trans-linux sources "-DRON -fcommon" &
rc=0; for j in $(jobs -p); do wait "$j" || rc=1; done
exit $rc
