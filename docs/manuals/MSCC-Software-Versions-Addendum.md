# MSCC Software Versions Addendum

**Release R12-01-2** · 2026-12-01

The Operator's Guides describe how MSCC works; this addendum lists the version numbers that
go with the current release. It is updated with every release, so the guides don't change
when only version numbers do. Downloads and what changed in each release:
<https://github.com/w4mmp-ron/mscc-station/releases> (Windows details: `installers/windows/CHANGELOG.md`).

## Installers

| Computer | File |
|---|---|
| Windows | `mscc-net9-R12-01-1-install.exe` → `C:\mscc-net9` |
| Raspberry Pi (64-bit, Pi 4 / Pi 5) | `mscc_1.0.115_arm64.deb` |
| Raspberry Pi Zero 2 W (no sound card) | `mscc_1.0.115+zero1_arm64.deb` instead of `mscc_1.0.115_arm64.deb` |

Ubuntu packages: not in this release (R11-25-0 has 1.0.105 / 1.7.08 amd64).

## MSCC programs

| Program | Windows | Raspberry Pi | Ubuntu |
|---|---|---|---|
| MSCC client | WPF 12.1.1 | — | — |
| ms-sdr (server) | 3.219 | 3.228 | 3.215 |
| recv (receive server) | 3.158 | 3.160 | 3.157 |
| trans (transmit server) | 3.162 | 3.168 | 3.163 |

Windows servers 3.219 / 3.158 / 3.162: they now have the Pi features below (FM, session release, SWR over CAT, CW carrier, mic buffer); not yet tested on the air. WPF 12.1.1: no SWR meter settings (the server reads the meter; Windows readings return when the Windows ms-sdr sends them by default). 12.1.0: TX BW remembered. Details: Windows change log.

Pi ms-sdr 3.228 / trans 3.168: FM deviation 2.5 kHz below 29.0 MHz (FCC limit), 5 kHz from 29.0 MHz up (10 m repeaters and simplex). 3.227: two SWR meters, `SWR_METER_IP_HF=` / `SWR_METER_IP_LF=` (IP or name), LF meter below 1.8 MHz; meter readings to the client by default. Pi FM (trans 3.166 / 3.167, recv 3.159 / 3.160, ms-sdr 3.220): transmit audio 300 Hz to 3 kHz with pre-emphasis, CTCSS tone for repeaters; receive 300 Hz to 3 kHz, noise squelch (`FM_SQUELCH=0;` in the Pi's mscc.ini turns it off), ±7.5 kHz filter. Stored CW carrier: `CW_CARRIER=1;` in the Pi's mscc.ini (Pi install guide). `mscc status` lists packages, servers, firmware and the newest release. Windows ms-sdr 3.214 and later: Zadig or WinUSB (Black Pill 3.17+ needs no Zadig).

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
