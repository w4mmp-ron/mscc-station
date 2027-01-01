#!/bin/bash
# Build the server tests in $OUT. The servers' main() is renamed; no server program is made.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd); export OUT=${OUT:-/tmp/mscc-core-tests}
bash "$HERE/build-server-objects.sh"
objs() { ls "$OUT/$1"/*.o | grep -v -E "/($2)\.o$"; }
F="-O1 -g -w -std=gnu17 -D__linux__ -iquote $HERE"
objcopy --redefine-sym main=ms_sdr_main "$OUT/ms/main.o" "$OUT/ms/main_nomain.obj"
gcc $F -iquote "$ROOT/rpi/ms-sdr-linux/source" -Wl,--wrap=Sleep,--wrap=Stop_all -o "$OUT/test_ms_sdr" \
    "$HERE/test_ms_sdr.c" "$HERE/fake_radio.c" "$OUT/ms/main_nomain.obj" $(objs ms "main|usbcmd") -lpthread -lm -lutil
# The freestanding resampler (C++) is needed to link; built once.
cpp() { # tag dir
    ls "$ROOT/rpi/$2"/sources/*.cpp "$ROOT/rpi/$2"/sources/resampler/*.cpp | while read -r f; do
        o="$OUT/$1/$(basename "$f" .cpp).cpp.o"; [ -f "$o" ] && [ "$o" -nt "$f" ] || echo "$f $o"
    done | xargs -r -P "$(nproc)" -L1 sh -c "g++ -O1 -w -std=c++17 -iquote $ROOT/rpi/$2/sources -iquote $ROOT/rpi/$2/sources/resampler -DRESAMPLER_OUTER_NAMESPACE=mscc -c \$0 -o \$1"
}
cpp rx SDRcore-recv-linux; cpp tx SDRcore-trans-linux
gcc $F -O2 -DRON -iquote "$ROOT/rpi/SDRcore-recv-linux/sources" -o "$OUT/test_recv_chain" "$HERE/test_recv_chain.c" \
    $(objs rx main) -lportaudio -lpthread -lm -lstdc++
objcopy --redefine-sym main=trans_main "$OUT/tx/main.o" "$OUT/tx/main_nomain.obj"
gcc $F -O2 -DRON -iquote "$ROOT/rpi/SDRcore-recv-linux/sources" -o "$OUT/test_wwv" "$HERE/test_wwv.c" \
    $(objs rx main) -lportaudio -lpthread -lm -lstdc++
gcc $F -O2 -DRON -iquote "$ROOT/rpi/SDRcore-recv-linux/sources" -o "$OUT/test_freq_cal" "$HERE/test_freq_cal.c" \
    $(objs rx main) -lportaudio -lpthread -lm -lstdc++
gcc $F -O2 -DRON -iquote "$ROOT/rpi/SDRcore-recv-linux/sources" -o "$OUT/test_tun_quiet" "$HERE/test_tun_quiet.c" \
    $(objs rx main) -lportaudio -lpthread -lm -lstdc++
gcc $F -O2 -DRON -iquote "$ROOT/rpi/SDRcore-recv-linux/sources" -o "$OUT/test_remote_level" "$HERE/test_remote_level.c" -lpthread -lm
# test_audio.c brings its own sound system: no -lportaudio.
objcopy --redefine-sym main=recv_main "$OUT/rx/main.o" "$OUT/rx/main_nomain.obj"
gcc $F -DRON -fcommon -DRECV -iquote "$ROOT/rpi/SDRcore-recv-linux/sources" -Wl,--wrap=Sleep -o "$OUT/test_audio_recv" "$HERE/test_audio.c" \
    "$OUT/rx/main_nomain.obj" $(objs rx main) -lpthread -lm -lstdc++
gcc $F -DRON -fcommon -iquote "$ROOT/rpi/SDRcore-trans-linux/sources" -Wl,--wrap=Sleep -o "$OUT/test_audio_trans" "$HERE/test_audio.c" \
    "$OUT/tx/main_nomain.obj" $(objs tx main) -lpthread -lm -lstdc++
gcc $F -DRON -fcommon -iquote "$ROOT/rpi/SDRcore-trans-linux/sources" -o "$OUT/test_trans" "$HERE/test_trans.c" \
    "$OUT/tx/main_nomain.obj" $(objs tx main) -lportaudio -lpthread -lm -lstdc++
