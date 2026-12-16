# MSCC Software Versions Addendum

**Release R12-15-6** · 2026-12-15

The Operator's Guides describe how MSCC works; this addendum lists the version numbers that
go with the current release. It is updated with every release, so the guides don't change
when only version numbers do. Downloads and what changed in each release:
<https://github.com/w4mmp-ron/mscc-station/releases> (Windows details: `installers/windows/CHANGELOG.md`).

## Installers

| Computer | File |
|---|---|
| Windows | `mscc-net9-R12-15-6-install.exe` → `C:\mscc-net9` |
| Raspberry Pi (64-bit, Pi 4 / Pi 5) | `mscc_1.0.123_arm64.deb` |
| Raspberry Pi Zero 2 W (no sound card) | `mscc_1.0.123+zero1_arm64.deb` instead of `mscc_1.0.123_arm64.deb` |
| Raspberry Pi, 32-bit Raspberry Pi OS (Trixie) | `mscc_1.0.123_armhf.deb` (Zero 2 W: `mscc_1.0.123+zero1_armhf.deb`) |

## MSCC programs

| Program | Windows | Raspberry Pi | Ubuntu |
|---|---|---|---|
| MSCC client | WPF 12.15.6 | — | — |
| ms-sdr (server) | 3.238 | 3.234 | 3.215 |
| recv (receive server) | 3.163 | 3.161 | 3.157 |
| trans (transmit server) | 3.184 | 3.173 | 3.163 |

WPF 12.15.6: RADE voice V1 and V2 with FreeDV Reporter, VOX (Phones, Remote Phones and RADE), ALC meter in dB of ALC (0-6 dB), Phones sliders greyed in Remote, Remote window volumes stay in the setup in use, removes old firmware files left by earlier installs (start it once after installing over an older MSCC), RADE Mic EQ (TX) under Mic vol, Playback EQ shows its dB, setup title shows the plain version, sound devices saved by their full name, CW keyer type set from the radio firmware (Legacy: external keyer; MKII: built-in keyer on the first connect).

ms-sdr (Windows 3.238, Pi 3.234) sets the CW keyer type from the radio firmware at start: Legacy always the external keyer; MKII the built-in keyer once on a new install (`KEYER_AUTO=1` in `mscc.ini`). recv and trans unchanged since R12-14-0. Pi MSCC Init 1.0.19: keyer type Automatic / MKII built-in / External. Windows and Pi numbers differ because each build counts up on its own.


## Radio firmware

The calibration is stored in the radio. Older PSoC firmware (for example 3.246) still works. The
title bar shows **FW: major.minor**; the major number tells which radio it is. If yours is lower,
update it (Operator's Guide, Chapter 3).

| Radio | Firmware | Status |
|---|---|---|
| Proficio Legacy | 1.239 | **untested** |
| Geminus MKII | 2.158 | **untested** |
| Proficio MKII PTT | 3.248 | tested, Windows + Pi (receive, transmit, CW, CW carrier) |
| Proficio MKII ATU | 4.249 | **untested** |
| Geminus Legacy | 5.156 | **untested** |
| Ultimus Legacy | 6.239 | **untested** |
| Ultimus MKII ATU | 7.249 | **untested** |
| Ultimus MKII PTT | 8.248 | **untested** |
| Black Pill board (any radio) | 3.29 (no Zadig) | tested (Proficio MKII), Pi + Windows |
| Black Pill bootloader | 2026-11-16 (WinUSB in flash mode) | tested on the Pi |

In the PSoC images: no Zadig (WinUSB) and the stored CW carrier. New in R12-15-0: each version comes as two files: `-WinUSB` (normal, Windows' own driver) and `-Zadig` (for programs that need the Zadig driver, such as HDSDR). **Windows, `-WinUSB`:** after the update, remove the Zadig driver once (Burning PSoC Firmware guide); left on, the radio stops answering in CW. Files: `C:\mscc-net9\PSoC Firmware\` and `Black Pill Firmware\`; Pi `/usr/share/mscc/firmware/`.

## Keyer (MKII daughter board)

| Item | Version | Status |
|---|---|---|
| Keyer firmware | `Keyer-MCU-app-20261126.hex` (prosigns, repeat play) | tested (Proficio MKII with Black Pill) |
| Keyer bootloader (put on once with the PICkit) | version 2, in `Keyer-MCU-full-20261126.hex` | tested |
| Keyer Firmware Update (window and command line) | R11-12-4 | tested on Windows and Raspberry Pi |

Keyer update needs Black Pill 3.16 or later. Files: `C:\mscc-net9\Keyer Firmware\` and `/usr/share/mscc/firmware/keyer/`.
