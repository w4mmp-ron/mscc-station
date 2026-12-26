# MSCC Software Versions Addendum

**Release R12-25-2** · 2026-12-25

The Operator's Guides describe how MSCC works; this addendum lists the version numbers that
go with the current release. It is updated with every release, so the guides don't change
when only version numbers do. Downloads and what changed in each release:
<https://github.com/w4mmp-ron/mscc-station/releases> (Windows details: `installers/windows/CHANGELOG.md`).

## Installers

| Computer | File |
|---|---|
| Windows | `mscc-net9-R12-25-2-install.exe` → `C:\mscc-net9` |
| Raspberry Pi (64-bit, Pi 4 / Pi 5) | `mscc_1.0.129_arm64.deb` |
| Raspberry Pi Zero 2 W (no sound card) | `mscc_1.0.129+zero1_arm64.deb` instead of `mscc_1.0.129_arm64.deb` |
| Raspberry Pi, 32-bit Raspberry Pi OS (Trixie) | `mscc_1.0.129_armhf.deb` (Zero 2 W: `mscc_1.0.129+zero1_armhf.deb`) |

## MSCC programs

| Program | Windows | Raspberry Pi | Ubuntu |
|---|---|---|---|
| MSCC client | WPF 12.25.2 | — | — |
| ms-sdr (server) | 3.246 | 3.242 | 3.215 |
| recv (receive server) | 3.165 | 3.164 | 3.157 |
| trans (transmit server) | 3.186 | 3.176 | 3.163 |

WPF 12.25.2: saved filters load at every start, the peak marker stays on its signal, RWM replaces CHU on the USER button. Still in it: FreeDV Reporter right-click for QRZ.com, BASELINE AUTO (off until ticked), FreeDV Reporter messages, RADE microphone AGC, reconnect after a lost connection, transmit time limit (SETTINGS, 10 minutes unless changed), CW controls at start, NR level and CW bandwidth kept, RIT on VFO A only, RADE V1 / V2 with FreeDV Reporter, VOX, ALC meter in dB, RADE Mic EQ, CW pitch 400 / 600 / 700 / 800 Hz, CW keyer type from the radio firmware.

Servers: a client that leaves or is lost no longer leaves the radio in transmit; only the connected client can operate the radio over the network; the radio is found again after a USB fault; CW filter centred at 700 / 800 Hz; clean FM on frequency. Windows tested on a radio; **the Pi servers are not yet tested on a Pi.** **Needs the R12-20-1 radio firmware.** Pi MSCC Init 1.0.19: keyer type Automatic / MKII built-in / External.

## Radio firmware

The calibration is stored in the radio. This release needs the PSoC firmware below. The
title bar shows **FW: major.minor**; the major number tells which radio it is. If yours is lower,
update it (Operator's Guide, Chapter 3).

| Radio | Firmware | Status |
|---|---|---|
| Proficio Legacy | 1.246 | tested; RF frequency not measured |
| Geminus MKII | 2.163 | **untested** |
| Proficio MKII PTT | 3.253 | **untested** |
| Proficio MKII ATU | 4.254 | **untested** |
| Geminus Legacy | 5.161 | **untested** |
| Ultimus Legacy | 6.246 | **untested** |
| Ultimus MKII ATU | 7.254 | **untested** |
| Ultimus MKII PTT | 8.253 | **untested** |
| Black Pill board (any radio) | 3.31 (no Zadig; CW transmit follows the pitch) | tested (Proficio MKII), Windows: receive + sidetone pitch; transmit frequency not measured |
| Black Pill bootloader | 2026-11-16 (WinUSB in flash mode) | tested on the Pi |

New in R12-20-1: the radio takes the first CW pitch MSCC sends, 400 Hz too. Needs ms-sdr 3.245 (Windows) / 3.238 (Pi); with older firmware 400 Hz is not set at start. Each version comes as two files: `-WinUSB` (normal, Windows' own driver) and `-Zadig` (for programs that need the Zadig driver, such as HDSDR). **Windows, `-WinUSB`:** after the update, remove the Zadig driver once (Burning PSoC Firmware guide); left on, the radio stops answering in CW. Files: `C:\mscc-net9\PSoC Firmware\` and `Black Pill Firmware\`; Pi `/usr/share/mscc/firmware/`.

## Keyer (MKII daughter board)

| Item | Version | Status |
|---|---|---|
| Keyer firmware | `Keyer-MCU-app-20261216.hex` (prosigns, repeat play, sidetone 400 / 600 / 700 / 800 Hz) | tested (Proficio MKII with Black Pill) |
| Keyer bootloader (put on once with the PICkit) | version 2, in `Keyer-MCU-full-20261216.hex` | tested |
| Keyer Firmware Update (window and command line) | R11-12-4 | tested on Windows and Raspberry Pi |

Keyer update needs Black Pill 3.16 or later. Files: `C:\mscc-net9\Keyer Firmware\` and `/usr/share/mscc/firmware/keyer/`.
