# MSCC Software Versions Addendum

**Release R12-11-0** · 2026-12-11

The Operator's Guides describe how MSCC works; this addendum lists the version numbers that
go with the current release. It is updated with every release, so the guides don't change
when only version numbers do. Downloads and what changed in each release:
<https://github.com/w4mmp-ron/mscc-station/releases> (Windows details: `installers/windows/CHANGELOG.md`).

## Installers

| Computer | File |
|---|---|
| Windows | `mscc-net9-R12-11-0-install.exe` → `C:\mscc-net9` |
| Raspberry Pi (64-bit, Pi 4 / Pi 5) | `mscc_1.0.119_arm64.deb` |
| Raspberry Pi Zero 2 W (no sound card) | `mscc_1.0.119+zero1_arm64.deb` instead of `mscc_1.0.119_arm64.deb` |
| Raspberry Pi, 32-bit Raspberry Pi OS (Trixie) | `mscc_1.0.119_armhf.deb` (Zero 2 W: `mscc_1.0.119+zero1_armhf.deb`) |

Ubuntu packages: not in this release (R11-25-0 has 1.0.105 / 1.7.08 amd64).

## MSCC programs

| Program | Windows | Raspberry Pi | Ubuntu |
|---|---|---|---|
| MSCC client | WPF 12.11.0 | — | — |
| ms-sdr (server) | 3.235 | 3.232 | 3.215 |
| recv (receive server) | 3.163 | 3.161 | 3.157 |
| trans (transmit server) | 3.171 | 3.169 | 3.163 |

WPF 12.11.0: RADE voice V1 and V2 with FreeDV Reporter; new: RADE on this PC when the servers run here (the Remote button becomes RADE).

The Windows servers have the Pi changes: RADE end of over on the foot switch, power at connect, FM deviation, two SWR meters, stored CW carrier.

Pi servers unchanged; 1.0.119 only carries the new PSoC firmware. Windows and Pi server numbers differ because each build counts up on its own.


## Radio firmware

The radio firmware in this release is below (the calibration is stored in the radio). The PSoC
images are new; only Proficio MKII PTT 3.248 is tested on a radio so far: the older ones (for example 3.246) still work. After you connect, the client's title bar shows the radio's firmware as
**FW: major.minor**; the major number tells which radio it is. If yours is lower, update it
(Operator's Guide, Chapter 3).

| Radio | Firmware | Status |
|---|---|---|
| Proficio Legacy | 1.239 | **untested** |
| Geminus MKII | 2.158 | **untested** |
| Proficio MKII PTT | 3.248 | tested, Windows + Pi (receive, transmit, CW) |
| Proficio MKII ATU | 4.249 | **untested** |
| Geminus Legacy | 5.156 | **untested** |
| Ultimus Legacy | 6.239 | **untested** |
| Ultimus MKII ATU | 7.249 | **untested** |
| Ultimus MKII PTT | 8.248 | **untested** |
| Black Pill board (any radio) | 3.29 (no Zadig) | tested (Proficio MKII), Pi + Windows |
| Black Pill bootloader | 2026-11-16 (WinUSB in flash mode) | tested on the Pi |

New in the PSoC images: no Zadig on Windows (WinUSB, as the Black Pill) and the stored CW carrier. All eight PSoC images and the Black Pill use the USB name Multus IQ; the MKII ones pass 0x9D (paddle Farnsworth) to the keyer (tested on all MKII radios).

Files: Windows `C:\mscc-net9\PSoC Firmware\` and `Black Pill Firmware\`; Pi `/usr/share/mscc/firmware/`.

**Windows, PSoC radios:** after updating to this firmware, remove the Zadig driver once (Burning PSoC Firmware guide, "Remove the Zadig driver"; Windows Operator's Guide, Chapter 3, step 11). With the Zadig driver left on, the radio stops answering in CW. A PC that never had Zadig needs nothing.

## Keyer (MKII daughter board)

| Item | Version | Status |
|---|---|---|
| Keyer firmware | `Keyer-MCU-app-20261126.hex` (prosigns, repeat play) | tested (Proficio MKII with Black Pill) |
| Keyer bootloader (put on once with the PICkit) | version 2, in `Keyer-MCU-full-20261126.hex` | tested |
| Keyer Firmware Update (window and command line) | R11-12-4 | tested on Windows and Raspberry Pi |

Keyer update needs Black Pill 3.16 or later. Files: `C:\mscc-net9\Keyer Firmware\` and `/usr/share/mscc/firmware/keyer/`.
