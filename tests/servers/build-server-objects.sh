#!/bin/bash
# Compile the real Pi server sources into $OUT/{ms,rx,tx}. Never writes to the source tree,
# never links or runs a server.
set -u
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd)
OUT=${OUT:-/tmp/mscc-core-tests}
CC1="gcc -O1 -g -w -std=gnu17 -D__linux__"
build() {  # tag  dir  srcdir  extra flags
    mkdir -p "$OUT/$1"; cd "$ROOT/rpi/$2" || exit 1
    # By content, not by time: the WSL clock can be ahead of Windows, and a file changed just after a
    # build then looked older than its object, so the old code was tested.
    local hdr; hdr=$(cat $3/*.h | cksum)
    for f in $3/*.c; do
        o="$OUT/$1/$(basename "$f" .c).o"; sum="$hdr $4 $CC1 $(cksum < "$f")"
        [ -f "$o" ] && [ "$(cat "$o.sum" 2>/dev/null)" = "$sum" ] && continue
        rm -f "$o"; echo "$sum" > "$o.sum"; echo "$f $o"
    done | xargs -r -P "$(nproc)" -L1 sh -c "$CC1 -iquote $3 $4 -c \$0 -o \$1 || exit 255" || exit 1
}
build ms ms-sdr-linux source "" &
build rx SDRcore-recv-linux sources "-DRON -fcommon" &
build tx SDRcore-trans-linux sources "-DRON -fcommon" &
rc=0; for j in $(jobs -p); do wait "$j" || rc=1; done
exit $rc
