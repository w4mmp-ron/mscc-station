# MSCC Software Versions Addendum

**Release R12-30-3** · 2026-12-30

The manuals describe how MSCC works; this addendum lists the version numbers that
go with the current release. It is updated with every release, so the guides don't change
when only version numbers do. Downloads and what changed in each release:
<https://github.com/w4mmp-ron/mscc-station/releases> (Windows details: `installers/windows/CHANGELOG.md`).

## Installers

| Computer | File |
|---|---|
| Windows | `mscc-net9-R12-30-3-install.exe` → `C:\mscc-net9` |
| Raspberry Pi (64-bit, Pi 4 / Pi 5) | `mscc_1.0.137_arm64.deb` |
| Raspberry Pi Zero 2 W (no sound card) | `mscc_1.0.137+zero1_arm64.deb` instead of `mscc_1.0.137_arm64.deb` |
| Raspberry Pi, 32-bit Raspberry Pi OS (Trixie) | `mscc_1.0.137_armhf.deb` (Zero 2 W: `mscc_1.0.137+zero1_armhf.deb`) |

## MSCC programs

| Program | Windows | Raspberry Pi | Ubuntu |
|---|---|---|---|
| MSCC client | WPF 12.30.3 | — | — |
| ms-sdr (server) | 3.255 | 4.0 | 3.215 |
| recv (receive server) | 3.172 | 3.171 | 3.157 |
| trans (transmit server) | 3.188 | 3.178 | 3.163 |

WPF 12.30.3: U.S. dates on the clocks, user manual on SETTINGS and F1, FREQ CAL in about 5 seconds, WWV clock, TUN goes off before a band or VFO change, an SWR fault switches everything off, safe settings files, your receive filter stays after TUN, Phones / Digital agrees with the sound at connect, peak marker, FreeDV Reporter, BASELINE AUTO, RADE microphone AGC, reconnect after a lost connection, transmit time limit (SETTINGS, 10 minutes unless changed), RIT on VFO A only, RADE V1 / V2 with FreeDV Reporter, VOX, ALC meter in dB, RADE Mic EQ, CW pitch 400 / 600 / 700 / 800 Hz, CW keyer type from the radio firmware.

Servers: recv measures the carrier for FREQ CAL and reads the time from WWV; the Windows recv / trans keep running when a headset is unplugged and find it again by name; a client that leaves or is lost no longer leaves the radio in transmit; only the connected client can operate the radio over the network; the radio is found again after a USB fault; CW filter centred at 700 / 800 Hz; clean FM on frequency. ms-sdr 3.255 tested on Windows with a Proficio Legacy; 4.0 (follows 3.255) **not yet tested with a radio on a Pi**. **Needs the radio firmware below.** Pi MSCC Init 1.0.19: keyer type Automatic / MKII built-in / External.

## Radio firmware

The calibration is stored in the radio. This release needs the PSoC firmware below. The
title bar shows **FW: major.minor**; the major number tells which radio it is. The PSoC
numbers started again on 2026-12-26: **1.200 is newer than 1.249.** If yours is not the one below,
update it (Updating Firmware guide).

| Radio | Firmware | Status |
|---|---|---|
| Proficio Legacy | 1.200 | tested (Windows, Pi); RF frequency not measured |
| Geminus MKII | 2.1 | **untested** |
| Proficio MKII PTT | 3.200 | **untested** |
| Proficio MKII ATU | 4.200 | **untested** |
| Geminus Legacy | 5.1 | **untested** |
| Ultimus Legacy | 6.200 | **untested** |
| Ultimus MKII ATU | 7.200 | **untested** |
| Ultimus MKII PTT | 8.200 | **untested** |
| Black Pill board (any radio) | 3.31 (no Zadig; CW transmit follows the pitch) | tested (Proficio MKII), Windows: receive + sidetone pitch; transmit frequency not measured |
| Black Pill bootloader | 2026-11-16 (WinUSB in flash mode) | tested on the Pi |

New: every PSoC radio keeps AMP CAL in the radio (needs ms-sdr 3.249 / 3.245 or later), and the stored CW carrier is gone. Each version comes as two files: `-WinUSB` (normal, Windows' own driver) and `-Zadig` (for programs that need the Zadig driver, such as HDSDR). **Windows, `-WinUSB`:** after the update, remove the Zadig driver once (Burning PSoC Firmware guide); left on, the radio stops answering in CW. Files: `C:\mscc-net9\PSoC Firmware\` and `Black Pill Firmware\`; Pi `/usr/share/mscc/firmware/`.

## Keyer (MKII daughter board)

| Item | Version | Status |
|---|---|---|
| Keyer firmware | `Keyer-MCU-app-20261216.hex` (prosigns, repeat play, sidetone 400 / 600 / 700 / 800 Hz) | tested (Proficio MKII with Black Pill) |
| Keyer bootloader (PICkit, once) | version 2, in `Keyer-MCU-full-20261216.hex` | tested |
| Keyer Firmware Update | R12-26-0 (Pi: R11-12-4) | tested; Windows on WinUSB **untested** |

Keyer update needs Black Pill 3.16 or later. Files: `C:\mscc-net9\Keyer Firmware\` and `/usr/share/mscc/firmware/keyer/`.
