#!/bin/sh
# Build librade.dll (freedv/rade_c) + mscc_rade.dll for the WPF client, in WSL (Debian) with MinGW.
# One-time tools (as root): apt-get install -y mingw-w64 cmake git autoconf automake libtool wget
# Usage: sh build-rade.sh [rade_c commit]    Output: ./bin/ (librade.dll, mscc_rade.dll, libssp-0.dll)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
WORK=${RADE_WORK:-$HOME/rade}
COMMIT=${1:-79e3374}
CC=x86_64-w64-mingw32-gcc

mkdir -p "$WORK"
if [ ! -d "$WORK/rade_c" ]; then
    git clone -q https://github.com/freedv/rade_c.git "$WORK/rade_c"
fi
cd "$WORK/rade_c"
git fetch -q || true
git checkout -q "$COMMIT"

mkdir -p build_win && cd build_win
cmake -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-mingw64.cmake -DCMAKE_BUILD_TYPE=Release .. > cmake.log
make -j8 rade > make.log

OPUS=build_opus-prefix/src/build_opus
CXX=x86_64-w64-mingw32-g++
T="$HERE/fdvtext/pipeline"
# V1 callsign text (freedv-backend c649de53, BSD-2): C++, linked with static libstdc++
for f in rade_text ldpc_encode ldpc_decode; do
    $CXX -O2 -std=c++17 -c -o fdv_$f.o "$T/$f.cpp" -I"$T" -I../src -I$OPUS/dnn -I$OPUS/celt -I$OPUS/include -I$OPUS
done
# V2 callsign text (freedv-backend radev2-dev, BSD-2): same function names as V1,
# so its rade_text_* functions are renamed rade2_text_* in the object file
T2="$HERE/fdvtext2/pipeline"
$CXX -O2 -std=c++17 -c -o fdv2_rade_text_raw.o "$T2/rade_text.cpp" -I"$T2"
R=""
for fn in create destroy generate_tx_string tx_next_symbol set_rx_callback rx_symbol \
          enable_stats_output rx_reset enable_rx_combining enable_rx_combine_confirm; do
    R="$R --redefine-sym rade_text_$fn=rade2_text_$fn"
done
x86_64-w64-mingw32-objcopy $R fdv2_rade_text_raw.o fdv2_rade_text.o
if x86_64-w64-mingw32-nm -g --defined-only fdv2_rade_text.o | grep -q ' rade_text_'; then
    echo "V2 rade_text rename incomplete" >&2; exit 1
fi
$CC -O2 -Wall -c -o mscc_rade.o "$HERE/mscc_rade.c" \
    -I../src -I"$T" -I$OPUS/dnn -I$OPUS/celt -I$OPUS/include -I$OPUS
$CXX -shared -o mscc_rade.dll mscc_rade.o fdv_rade_text.o fdv_ldpc_encode.o fdv_ldpc_decode.o fdv2_rade_text.o \
    -Lsrc -lrade $OPUS/.libs/libopus.a -lm -lssp -static-libgcc -static-libstdc++ -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic

mkdir -p "$HERE/bin"
cp src/librade.dll mscc_rade.dll "$HERE/bin/"
cp "$($CC -print-file-name=libssp-0.dll)" "$HERE/bin/"
echo "rade_c $(git rev-parse --short HEAD)" > "$HERE/bin/VERSION.txt"
ls -l "$HERE/bin"
