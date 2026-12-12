# Radio PSoC firmware

PSoC Creator / Keil trees for Multus radio application firmware. Moved here so the repo root stays cleaner.

**Host:** build and flash work on **Shack** (only Keil license). Do not plan PSoC compile on NEW-HP, stew-HP, or Pi.

## Layout

| Path | Radio / role | Current `FIRMWARE_VERSION_MAJOR` (as of 2026-09-20) |
|------|----------------|------------------------------------------------------|
| `Proficio-Ultimus-Legacy/` | Proficio Legacy **and** Ultimus Legacy (project `Proficio-Legacy`) | **1** / **6** |
| `Proficio-Ultimus-MKII-PTT/` | Proficio MKII PTT **and** Ultimus MKII PTT (project `Proficio-MKII-PTT`) | **3** / **8** |
| `Proficio-Ultimus-MKII-ATU/` | Proficio MKII ATU **and** Ultimus MKII ATU (project `Proficio-MKII-ATU`) | **4** / **7** |
| `Proficio-bootloader/` | Shared Proficio Creator bootloader project | (LOADER; MiniProg3 only) |
| `Geminus-Legacy/` | Geminus Legacy (separate hardware tree; app code = Geminus MKII since 5.153) | **5** |
| `Geminus-MKII/` | Geminus MKII | **2** |
| `<Tree>/Release/` (Geminus: `release/`) | **Current images only:** `<Radio>-<major>.<minor>.cyacd` / `.hex` | — |
| `original/` | Unversioned / undated `Radio.cyacd` / `.hex` snapshots. Not shipping images | — |

Planned major map (client header / factory cal key): **1** Proficio Legacy · **2** Geminus MKII · **3/4** Proficio MKII PTT/ATU · **5** Geminus Legacy · **6** Ultimus Legacy · **7** Ultimus MKII ATU · **8** Ultimus MKII PTT.

## Releases: version in the file name, in the tree's own `Release/` (2026-11-02)

Every build is saved under the version it reports, so two builds on the same day never overwrite
each other and nothing has to be dug out of `DP8051\...\Debug`:

- **Proficio / Geminus:** build in PSoC Creator. The post-build (`<Project>.cydsn\post-build-release.bat`
  -> `<Tree>\copy-release.bat` -> `copy-release.py`) copies the build to
  `<Tree>\Release\<Radio>-<major>.<minor>.cyacd` / `.hex`, e.g. `Proficio-Ultimus-MKII-ATU\Release\Proficio-MKII-ATU-4.244.cyacd`.
  Double-click `<Tree>\copy-release.bat` if the post-build didn't run.
  Geminus trees too since 11-02: `Geminus-MKII\release\Geminus-MKII-2.153`, `Geminus-Legacy\release\Geminus-Legacy-5.153`.
- **Ultimus:** `build-ultimus.bat` writes into the Proficio tree it builds from, e.g.
  `Proficio-Ultimus-MKII-ATU\Release\Ultimus-MKII-ATU-7.244.cyacd`.
- **No silent overwrite:** if that version's file already exists with different contents, the new
  build is saved as `...-4.244-b2` and you're told to bump `FIRMWARE_VERSION_MINOR`.
  **Bump the minor for every build you flash for testing.**

## Test builds (`<Tree>/Test/`, 2026-12-05)

Builds that have not been tried on a radio yet go in the tree's `Test/` folder, never `Release/`
(the installer takes the newest file from `Release/`). Now there: MKII PTT 3.247 / Ultimus 8.247 and
MKII ATU 4.248 / Ultimus 7.248, Legacy 1.238 / Ultimus 6.238, Geminus MKII 2.157 and Geminus
Legacy 5.155, the stored CW carrier (`CMD_SET_CW_CARRIER` 0x15, as the Black Pill
3.25: the host sends one 1 ms block of transmit I/Q in 6 x 64 bytes; in CW the transmit DMA plays
that block instead of the USB audio, so the server need not stream in CW). Code in `pcm3060.c`
(`PCM3060_Car*`), `usbvend01.c`, `main.c`. Pi ms-sdr 3.230+ uses it (Legacy and Geminus: 3.231+) with `CW_CARRIER=1` in mscc.ini.
Test: CW keying with `CW_CARRIER=1` (carrier on key-down, clean element edges, receive back after),
then SSB / digital to check the normal transmit audio still plays. Once tested, move the files to
`Release/`.

**No Zadig (2026-12-11), on top of the carrier builds:** MKII PTT 3.248 / Ultimus 8.248, MKII ATU
4.249 / Ultimus 7.249, Legacy 1.239 / Ultimus 6.239, Geminus MKII 2.158, Geminus Legacy 5.156.
Windows 10 / 11 binds its own WinUSB driver to the radio's control interface (interface 0) on
plug-in, as the Black Pill since 3.17: MS OS 1.0 descriptors (string 0xEE "MSFT100", vendor code
0x01, compatible ID `WINUSB`, DeviceInterfaceGUIDs `{0392A87C-DD95-4332-B37A-76EE39A7182C}`) in
`usbvend01.c`; TopDesign USBFS: "Include MS OS String Descriptor" ticked, Device Release (bcdDevice)
3 -> 4 so Windows asks again. The audio interfaces keep the Windows audio driver. Firmware updates
are unchanged: the LOADER is a HID device and never needed Zadig.
Test on Windows (PC that never had Zadig for 16C0:05DC, or remove that driver first): update with
the `.cyacd`, plug in, Device Manager shows the control interface under "Universal Serial Bus
devices" with WinUSB, no Zadig; ms-sdr logs WinUSB and the radio works (receive, transmit, CW).
WinUSB only: a PC with the Zadig driver must remove it first (Burning PSoC Firmware guide, "Remove the Zadig driver"), or the radio stops answering in CW.

## Ultimus builds (from the Proficio trees, 2026-10-31)

Ultimus radios are hand-buildable (through-hole) Proficios: same firmware, different major
(6 Legacy, 8 MKII PTT, 7 MKII ATU) and USB product string "Ultimus". They are built from the
Proficio trees, so a Proficio fix is an Ultimus fix:

1. Build the Proficio project in PSoC Creator (Shift+F6).
2. Run `build-ultimus.bat` (or `py -3 build-ultimus.py legacy|mkii-ptt|mkii-atu|all`).
3. Output: `Proficio-Ultimus-<radio>/Release/Ultimus-<radio>-<major>.<minor>.cyacd` / `.hex`.

The script works in a git-ignored copy (`_ultimus-build/`), recompiles the application with
`DF(ULTIMUS)` (the `#ifdef ULTIMUS` in `basic-plus.h` picks the major), patches the USB product
string, and links / makes the .cyacd with the same tools and options as Creator. A tree without
the `#ifdef ULTIMUS` switch is skipped. All three Proficio trees have it. The old separate `Ultimus-*`
source trees were removed on 2026-11-02 and the Proficio trees renamed `Proficio-Ultimus-*`: one
source tree per radio family. If an Ultimus ever needs its own code, port it to a new tree then.

## Upload tools (not this folder)

| Host | CLI + GUI |
|------|-----------|
| Raspberry Pi | `firmware-programmers/rpi/psoc-usb-bootload/` |
| Ubuntu x86_64 | `firmware-programmers/debian/psoc-usb-bootload/` |

Field flash notes: each Proficio tree still has `STEW-FIRMWARE-UPDATE.md`.

## STM32 / other

`proficio-stm32f411-*`, Solidus, etc. stay at **repo root** — not PSoC Creator radio apps.

## Status (2026-11-16)

The top-level `release/` drop folder is gone. Current images live only in each tree's `Release/` (Geminus: `release/`):

| Radio | Major.Minor |
|-------|------------:|
| Proficio Legacy | 1.237 |
| Geminus MKII | 2.156 |
| Proficio MKII PTT | 3.246 |
| Proficio MKII ATU | 4.247 |
| Geminus Legacy | 5.154 (built, not hardware-tested) |
| Ultimus Legacy | 6.237 |
| Ultimus MKII ATU | 7.247 |
| Ultimus MKII PTT | 8.246 |

Creator project folders under Ultimus trees are still named `Proficio-*`. See `GROK-BUILD-FIRMWARE-MAJORS.md` for history / related client work.