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
$CC -O2 -Wall -shared -o mscc_rade.dll "$HERE/mscc_rade.c" \
    -I../src -I$OPUS/dnn -I$OPUS/celt -I$OPUS/include -I$OPUS \
    -Lsrc -lrade $OPUS/.libs/libopus.a -lm -lssp -static-libgcc

mkdir -p "$HERE/bin"
cp src/librade.dll mscc_rade.dll "$HERE/bin/"
cp "$($CC -print-file-name=libssp-0.dll)" "$HERE/bin/"
echo "rade_c $(git rev-parse --short HEAD)" > "$HERE/bin/VERSION.txt"
ls -l "$HERE/bin"
