# MSCC Software Versions Addendum

**Release R12-07-1** · 2026-12-07

The Operator's Guides describe how MSCC works; this addendum lists the version numbers that
go with the current release. It is updated with every release, so the guides don't change
when only version numbers do. Downloads and what changed in each release:
<https://github.com/w4mmp-ron/mscc-station/releases> (Windows details: `installers/windows/CHANGELOG.md`).

## Installers

| Computer | File |
|---|---|
| Windows | `mscc-net9-R12-07-1-install.exe` → `C:\mscc-net9` |
| Raspberry Pi (64-bit, Pi 4 / Pi 5) | `mscc_1.0.117_arm64.deb` |
| Raspberry Pi Zero 2 W (no sound card) | `mscc_1.0.117+zero1_arm64.deb` instead of `mscc_1.0.117_arm64.deb` |
| Raspberry Pi, 32-bit Raspberry Pi OS (Trixie) | `mscc_1.0.117_armhf.deb` (Zero 2 W: `mscc_1.0.117+zero1_armhf.deb`) |

Ubuntu packages: not in this release (R11-25-0 has 1.0.105 / 1.7.08 amd64).

## MSCC programs

| Program | Windows | Raspberry Pi | Ubuntu |
|---|---|---|---|
| MSCC client | WPF 12.7.1 | — | — |
| ms-sdr (server) | 3.220 | 3.232 | 3.215 |
| recv (receive server) | 3.158 | 3.160 | 3.157 |
| trans (transmit server) | 3.162 | 3.169 | 3.163 |

WPF 12.7.1: RADE V1 and V2 (V1 / V2 box beside RADE voice), V1 callsign sent and decoded ("heard"), sync counters. 12.7.0: FreeDV Reporter (REPORTER in the Remote window: live FreeDV stations, reports your RADE station). 12.6.0: RADE V2 digital voice in Remote Digital (end of over on PTT release). 12.4.x: quick split, XFC, band stack, Remote AF setups. Windows servers (Stew's builds) ms-sdr 3.220 / recv 3.158 / trans 3.162: not yet the Pi ms-sdr 3.228 to 3.232 changes. Details: Windows change log.

Pi ms-sdr 3.232: with RADE on, releasing the radio's PTT / foot switch holds transmit 0.6 s for the end of over. 3.230 / 3.231: stored CW carrier per radio. trans 3.169: ALC meter reads 0 at power 0. 3.229: power settings to the client at connect. 3.228 / trans 3.168: FM deviation 2.5 kHz below 29.0 MHz. 32-bit packages: same servers, for 32-bit Trixie.

Windows and Pi server numbers differ because each build counts up on its own.

## Radio firmware

The radio's firmware must be at least the version below for this release (the calibration is
stored in the radio). After you connect, the client's title bar shows the radio's firmware as
**FW: major.minor**; the major number tells which radio it is. If yours is lower, update it
(Operator's Guide, Chapter 3).

| Radio | Firmware | Status |
|---|---|---|
| Proficio Legacy | 1.237 | tested |
| Geminus MKII | 2.156 | tested |
| Proficio MKII PTT | 3.246 | tested |
| Proficio MKII ATU | 4.247 | tested |
| Geminus Legacy | 5.154 | **built, not hardware-tested** |
| Ultimus Legacy | 6.237 | tested |
| Ultimus MKII ATU | 7.247 | tested |
| Ultimus MKII PTT | 8.246 | tested |
| Black Pill board (any radio) | 3.29 (no Zadig; fixes its receive; keeps QRO cal; HDSDR / Quisk; Line devices; soft clocks; TX stats apart) | tested (Proficio MKII), Pi + Windows |
| Black Pill bootloader | 2026-11-16 (WinUSB in flash mode) | tested on the Pi |

All eight PSoC images and the Black Pill use the USB name Multus IQ; the MKII ones pass 0x9D (paddle Farnsworth) to the keyer (tested on all MKII radios).

Files: Windows `C:\mscc-net9\PSoC Firmware\` and `Black Pill Firmware\`; Pi `/usr/share/mscc/firmware/`.

## Keyer (MKII daughter board)

| Item | Version | Status |
|---|---|---|
| Keyer firmware | `Keyer-MCU-app-20261126.hex` (prosigns, repeat play) | tested (Proficio MKII with Black Pill) |
| Keyer bootloader (put on once with the PICkit) | version 2, in `Keyer-MCU-full-20261126.hex` | tested |
| Keyer Firmware Update (window and command line) | R11-12-4 | tested on Windows and Raspberry Pi |

Keyer update needs Black Pill 3.16 or later. Files: `C:\mscc-net9\Keyer Firmware\` and `/usr/share/mscc/firmware/keyer/`.
