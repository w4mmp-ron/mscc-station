#!/bin/bash
# Build (not with NOBUILD=1: run-tests.ps1 has done it) and run the server tests side by side; needs gcc, libportaudio-dev, libusb-1.0-0-dev.
HERE=$(cd "$(dirname "$0")" && pwd); export OUT=${OUT:-/tmp/mscc-core-tests}
[ -n "${NOBUILD:-}" ] || bash "$HERE/build-tests.sh" || exit 1
rc=0; pids=()
for t in test_ms_sdr test_recv_chain test_wwv test_freq_cal test_tun_quiet test_remote_level test_trans test_audio_recv test_audio_trans; do timeout 90 "$OUT/$t" > "$OUT/$t.txt" 2>&1 & pids+=("$!:$t"); done
for p in "${pids[@]}"; do
    wait "${p%%:*}"; r=$?; t=${p#*:}
    if [ "${1:-}" = -v ]; then cat "$OUT/$t.txt"; else grep -E '^  (FAIL|open|skip)|checks,' "$OUT/$t.txt"; fi
    [ $r -eq 0 ] || { rc=1; echo "FAILED: $t (exit $r)"; }
done
exit $rc
