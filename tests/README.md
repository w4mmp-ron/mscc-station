# MSCC tests

    powershell -ExecutionPolicy Bypass -File tests\run-tests.ps1

Runs in about a minute and cannot reach a radio: the tests link the real server sources with a fake
radio in place of the USB code, use their own ports and a temporary settings folder, and never start a
server program or open a sound card.

| Part | What it covers |
|---|---|
| `check-firmware.ps1` | no stored CW carrier code in the PSoC firmware, and only approved firmware files in the installer payload (`radio-psoc-firmware/approved-firmware.txt`); `stage.ps1` runs it too |
| `check-log-texts.ps1` | the servers' log texts use plain characters only (no long dash or arrow, which log viewers show as garbage) |
| `check-zip-logs.ps1` | Zip MSCC log files replaces private details in the zip, leaves the rest alone and never changes the logs (made-up logs in a temporary folder) |
| `servers/test_ms_sdr.c` | the real command loop and client watchdog: keying, losing the client, reconnecting, who may operate, settings files |
| `servers/test_recv_chain.c` | I/Q files played through the real receive chain: SSB, AM, FM, CW, AGC, S-meter, noise reduction, notch |
| `servers/test_trans.c` | transmit core: settings files, command port, remote mic |
| `servers/test_wwv.c` | WWV time decoder through the receiver's real audio callback, and the time sent to the client |
| `servers/test_freq_cal.c` | FREQ CAL measurement of a carrier through the receiver's real audio callback: accuracy, fading, noise, voice |
| `servers/test_tun_quiet.c` | TUN on / off in CW through the receiver's real audio callback: no noise burst; PTT, MONITOR and a refused TUN |
| `servers/test_remote_level.c` | Remote Phones goes out at the same level from the Windows and the Pi receiver |
| `servers/test_win_meter.c` | Windows ms-sdr gives up in 0.3 s on a WiFi SWR meter that does not answer (TUN must not wait) |
| `MSCC.Tests` | MSCC.Core against a fake server, WWV clock, jitter buffer, RADE V1/V2 (direct, with noise, and as I/Q files through the receiver), recording of received RADE overs |
| `no-side-effects.targets` | lets the WPF client be compiled without raising its version or copying to `C:\mscc-net9` |
| `check-windows-servers.ps1` | the Windows servers compile (they are not run) |
| `servers/test_win_audio.c` | Windows servers, run by the script above: sound devices renumbered, unplugged and back, with a pretended PortAudio |

The server tests use the Pi sources; of the Windows servers only the sound device code is tested, the rest is compiled.

**Your own recordings:** a stereo 96 kHz WAV of the radio's I/Q can be played through the receiver:

    wsl -d Debian -- /tmp/mscc-core-tests/test_recv_chain play /mnt/c/path/iq.wav USB /mnt/c/path/audio.wav

(modes AM LSB USB CW FM). `run-server-tests.sh -v` lists every check.
