# CLAUDE.md — sdrcore (Pi servers)

Claude's notes for the Pi servers `sdrcore-recv`, `sdrcore-trans` and `ms-sdr`
(Proficio / MSCC station). Owner: **Ron (W4MMP)**. Grok follows `AGENTS.md`; this
file is for Claude only.

**Shared rules for Ron and Stew are in `../CLAUDE.md` (repo root) and are not repeated here:**
keywords ("build" / "update the notes" / "cut release" / "stop"), pull first, nothing in git before
"cut release", ask before editing, one commit with specific paths, trees in step, versions, the
"cut release" checklist, build notes. This file adds only Ron's extras.

## Working with Ron (extras)

- Server trees in step = `rpi/*-linux` (also copied to V:), Windows `mscc-ui/windows-work-tree/`.
  Avalonia and Ubuntu (`linux/`) are in Stew's own repo (removed from this repo 2026-12-04).
- Ron does **not** `git pull` on the Pi. He copies the changed source files from Windows to the
  Pi and builds there. Give him the file list, not git steps.

## "Cut release": Ron's extras to the shared checklist

- Step 1: since 2026-12-01 the Pi build does not bump ms-sdr; the repo `version.h` is the master,
  raised by hand once per change (`make bump-version`) and copied to V: like any other file.
- **Windows servers = ours since R12-11-0 (Ron 2026-12-11):** built from `mscc-ui/windows-work-tree`
  (VS 2022 MSBuild, MFC; ms-sdr Win32, recv / trans x86) into `mscc-ui/Release/windows-wpf`, then
  stage.ps1. Pi server changes go into these trees in the same step (repo CLAUDE.md "Keep the trees
  in step"). ms-sdr bumps its own VERSION_MINOR at every build: set it one below the wanted number
  first. Stew's Windows servers (his N8VET/multus-mscc releases) are no longer taken. Before
  R12-11-0 they were (rules of 2026-12-04, see git history).
- **PSoC firmware = ours since R12-11-0 (Ron 2026-12-11, "using our servers and firmware"):** the
  newest build of each tree is in `<tree>/Release/` as two files of the same version,
  `-WinUSB` (Creator build) and `-Zadig` (`build-zadig.py`) (2026-12-15; `Test/` folders removed);
  stage.ps1 takes both of the highest number per radio (the numbers restarted 2026-12-26, 1.200 is newer
  than 1.249: keep old files out of `Release/`) into the payload and the Pi .deb takes both from there.
  R12-11-0 shipped the no-Zadig builds (PTT 3.248 / Ultimus 8.248, ATU 4.249 / 7.249, Legacy
  1.239 / 6.239, Geminus MKII 2.158, Geminus Legacy 5.156), not yet tested on a radio. Never take
  `original/` (stock firmware). Before R12-11-0 the PSoC firmware was always Stew's.
- Pi .deb: from the Pi build's binaries; the new .deb goes to `installers/rpi/` and V:\.
- **Pi Zero 2 W .deb (Ron 2026-11-26), every release:** after the normal mscc .deb, run
  `rpi/mscc-zero/make-zero-deb.sh <mscc_VER_arm64.deb> 1` (WSL; N = 1 for a new mscc version,
  +1 for a rebuild) -> `installers/rpi/zero/mscc_VER+zeroN_arm64.deb`. It is the normal package
  plus the dummy operator audio (OperatorNull / OperatorNullMic) and their MSCC Init entries
  (`rpi/mscc-zero/README.md`). Check it against the normal .deb (only control, conffiles, the
  PipeWire .conf, MSCC Init `devices.py` and the postinst differ; 2 files more). Attach it to the release with a version
  table row and a Downloads line: "Raspberry Pi Zero 2 W without a sound card: use this instead
  of `mscc_*.deb`". Mention it in `installers/rpi/INSTALL.md`.
- **Pi 32-bit (armhf) .deb (Ron 2026-12-02), every release:** for 32-bit Raspberry Pi OS **Trixie**.
  **Built on mscc-zero2 (32-bit Trixie) since 2026-12-04 (Ron); squireoaks is no longer used.**
  Trixie-built programs need glibc 2.41, so the 32-bit packages are Trixie only (32-bit Bookworm
  not supported; it was never tested). Login: `ssh -i ~/.ssh/proficio_ed25519 ron@mscc-zero2.local`.
  First time only (DONE 2026-12-06): `libusb-1.0-0-dev`, PortAudio headers (from `~/pa-trixie`) and
  the lib from `rpi/mscc-portaudio/armhf-t64` in `~/mscc-32b/local`; source goes in `~/mscc-32b/src`.
  If any Pi server changed: put the current source in `~/mscc-32b` on mscc-zero2
  (`git archive HEAD rpi/ms-sdr-linux rpi/SDRcore-recv-linux rpi/SDRcore-trans-linux`, old copy to
  `~/mscc-32b/old-<date>/`, strip CR), then in each tree
  `make BINDIR=~/mscc-32b/bin PORTAUDIO_PREFIX=~/mscc-32b/local PORTAUDIO_RPATH=/usr/local/lib`.
  Check with readelf only (ELF32 ARM); never run them. Copy `ms-sdr`, `sdrcore-recv`,
  `sdrcore-trans`, `psoc-bootloader` to `rpi/mscc-binaries-armhf/` (md5 must match mscc-zero2), then
  `wsl bash /mnt/c/Users/Ron/.grok/worktrees/rpi/mscc-deb/build-deb-from-windows.sh armhf`
  -> `installers/rpi/mscc_VER_armhf.deb` (same Version as the arm64 .deb; delete the older armhf .deb).
  Check it against the last armhf .deb: only control, the changed programs and the scripts may differ
  (PortAudio: `/usr/share/mscc/portaudio/time32` + `time64`, none in `/usr/local/lib`; the Trixie copy
  comes from `rpi/mscc-portaudio/armhf-t64`, rebuild it on mscc-zero2 only if PortAudio changes).
  Then the 32-bit Zero .deb: `rpi/mscc-zero/make-zero-deb.sh installers/rpi/mscc_VER_armhf.deb N`.
  Add both to the `scan-debs.sh` run. Attached to every release since R12-02-0: version table rows,
  Downloads lines "Raspberry Pi on 32-bit Raspberry Pi OS (Trixie)" / "Pi Zero 2 W on 32-bit
  Raspberry Pi OS (Trixie)", `installers/rpi/INSTALL.md` rows. Not to V:.
- Docs: also this file. **Keep this file short (Ron 2026-11-14):** the release entry and the
  entries it closes go straight to the end of `rpi/CLAUDE-history.md`, never into the Open list;
  only open items, rules and current setup stay here.
- Release: `gh release create R.. -R w4mmp-ron/mscc-station ...`.

## Folder rules

| Path | Rule |
|---|---|
| `rpi/SDRcore-recv-linux/`, `rpi/SDRcore-trans-linux/`, `rpi/ms-sdr-linux/` | **Working trees** (Pi source of truth). Claude edits here. |
| `swr-meter/ron/HF_SWR_R4_2/` | **Our copy of the WiFi SWR meter firmware** (R4.2 since 2026-11-21; folder + sketch renamed from HF_SWR_R4_1 so the build file name matches the version) (ESP32 Arduino; copied 2026-11-01 from Stew's `swr-meter/HF_SWR_R4_1/` @ 67fa644). In git since 2026-11-04: the source plus `swr-meter/ron/build/HF_SWR_R4_2.ino.bin` (the file to OTA-load at http://hf-swr-meter.local/update); other build output stays local. Claude edits here; Stew's copy is read-only. |
| Rest of `C:\Users\Ron\.grok\worktrees` | Read-only reference unless Ron says otherwise. |

Git repo root: `C:\Users\Ron\.grok\worktrees`.

## Open list (Ron, tidied 2026-12-09) - read first on resume

Closed and Stew items moved to the end of `rpi/CLAUDE-history.md` on 2026-12-09 (section "Open list tidy").

**Rules now:** no pause on the Pi servers (Ron 2026-12-06: "I own the PI stuff"). The WPF client is Ron's
(since 2026-11-28) and goes into the Windows installer at "cut release". The Windows
servers are ours since R12-11-0 (Ron 2026-12-11): a Pi server change also goes into
`mscc-ui/windows-work-tree` in the same step, and we build them (see "Cut release" above). No notes or lists for Stew (since 2026-12-04); Ubuntu and
Avalonia are in his own repo, and "cut release" builds no Ubuntu packages.

**Current list:**
- **PSoC firmware: frequency correction, 3 faults (examined 2026-12-29, Ron: "just keep this in your list", not started):**
  same in all five trees. (1) a new ppm is used before it has arrived over USB, so the old value can be stored;
  (2) the 100 Hz jump after a new ppm, which stays in CW until the frequency changes; (3) the correction is cut to
  whole Hz. ms-sdr already works around 1 and 2. Fixing 3 needs a firmware version check in ms-sdr (Pi + Windows).
  Proficio Legacy first. Ask Ron before starting. Details: note `project-freq-cal.md`.
- **FREQ CAL deviation bar (idea 2026-12-29, Ron: "no, put in the sdrcore plan", not started):** live bar on the FREQ CAL
  tab, under RESULT, zero in the centre, about +-10 Hz, with the number: how far the radio is from the carrier. Mainly for
  MANUAL. Green within 1 Hz, amber beyond, gray "no signal". recv measures about 1 s of signal, twice a second, while the
  tab is open; ms-sdr passes it on (Pi + Windows); hidden with older servers. Ask Ron before starting.
- **CTUN (plan only 2026-12-06, not started):** centre-locked tuning for WPF + Pi servers.
- **2026-12-13 work, committed d144b551 + manual 2fe1488b (details `CLAUDE-history.md` 2026-12-13):**
  server VOX, Phones auto level, peak ALC meter, CW carrier per mode, mic-jam fixes. Windows: ms-sdr
  3.237, trans 3.181, WPF 12.13.8 installed in C:\mscc-net9, tested good (12.13.7 = client VOX in RADE; 12.13.8 = FreeDV
  Reporter and Tuning Knob minimize to the taskbar). Pi: trans 3.170 + ms-sdr 3.233
  on V: and installed on zero2 (built there, old in ~/mscc/bak-20261213), VOX + CW_CARRIER=2 tested good
  on zero2 (Remote Phones). proficio: mscc 1.0.120 (release package) installed 12-13 (was 1.0.118;
  servers md5 = release), CW_CARRIER=1 there = CW only now; not radio-tested yet (CW carrier in CW, receive kept during SSB
  transmit). **Shipped in R12-13-0** (mscc 1.0.120, WPF 12.13.0).
  **After R12-13-0 (12-13 evening, not committed):** Phones auto level REMOVED (Ron: RADE-style
  processing not needed in Phones), Remote Phones gain x6.32 (was x2.5; a full-scale remote mic gave
  only ~5 dB of ALC), Icom-style voice ALC meter (trans sends peak gain reduction 0-12 dB -> 0-100).
  Pi trans 3.173 on zero2 only (3.171/3.172 in ~/mscc/bak-20261213); proficio + mscc-zero2 still
  3.170. Windows trans 3.184, WPF 12.13.4 (0-6 dB face, needle fix, ALCDIAG log). zero2 test: ALC
  hits hard (peaks 345 % / 222 % of the ALC point), needle pins. Manual updated (Phones Mic Gain,
  ALC meter 0-6 dB, COMPRESSION, Remote Mic vol; cover 12.13.4). Remote audio: server Mic Gain stays 100, the client Mic vol sets
  the level (MSCC_Client.ini REMOTE_MIC_VOL). WPF 12.13.5 (tested): in Remote the main Phones Volume and
  Mic Gain are greyed (Volume live with the speaker kept at the radio), server Mic Gain held at 100,
  local value kept in PHONES_MIC_LOCAL and put back at Remote off. Manual cover 12.13.5.
  **Released R12-14-0 (12-14):** Windows installer (WPF 12.14.0, trans 3.184), Pi mscc 1.0.121
  (trans 3.173; arm64, armhf, Zero both); proficio trans 3.173 installed (not radio-tested). Untested: VOX quiet in CW,
  CW_CARRIER=1 on the Pi 5 (PTT takeover during VOX tested good). Manual updated; only a new Settings -> Audio
  screenshot (VOX controls) is owed, when Ron takes one. TXDIAG log line (trans) can go later.
  **Released R12-14-1 (12-14):** Windows installer only (WPF 12.14.1: Remote window volumes stay in the setup in use);
  Pi mscc 1.0.121 debs unchanged (same files as R12-14-0).
- **Next:** a Pi / Linux remote guide, when Ron says.
- **Stand-alone keyer (Ron 2026-11-05, started; `worktrees/keyer-standalone`, pushed c46d5f2).**
  The PIC keyer as its own 9 V box (from Ron's Rev 2 schematic, N8VET): modern rigs only (VO1400
  key out, isolated), PTT / amp output fitted, rig audio pass-through kept (RX path normally
  closed CPC1117: no current), LM386 on switched 5 V, MCP1703 LDO, AO3401A reverse protection,
  speed knob 5-60 wpm, FN + paddle menu, 1590B-size aluminium box. Draft 1: spec, netlist, BOM
  (LCSC numbers), reference drawing, Eagle schematic in Rev 2 style (Ron imported it into
  EasyEDA: "much better"). **Next:** (1) confirm the (check) items; (2) LCSC footprints in
  EasyEDA, then send the exported .net for a check against NETLIST.md; (3) firmware: stand-alone
  build of keyer-buffer (menu, speed pot, battery check, sleep), PC bench first.
- **Opcodes:** the definitive list is `rpi/ms-sdr-linux/source/OPCODES.txt`; check it and update it for every new opcode.
- **Pill audio stats cron (2026-11-08):** `*/10 * * * * /usr/bin/python3 /home/ron/utils/audio-stats.py log`
  -> `~/.local/mscc/audio-stats.log`; check `grep '<<<' ~/.local/mscc/audio-stats.log`. Since 2026-11-17 the line also has `frame_err N` (pill I2S
  receive frame errors; > 0 = receive slip watch, see the blackpill CLAUDE.md).
  A few gaps / in_drop / out_under in a window with TUNE, band or mode changes are expected (trans
  stream reopen); Ron dropped that fix 2026-11-16 (no user impact; `CLAUDE-history.md`).
  **Black Pill 3.29+:** gaps / in_drop count receive only; transmit (+ 2 s) shows as `tx N s (Nx,
  in_drop_tx .., gaps_tx ..)` and never marks `<<<` (with `CW_CARRIER=2`, or `=1` before ms-sdr 3.233, recv stops reading during
  transmit). out_under still counts about one per trans stream stop.
- **Stored CW carrier: NOT for PSoC radios (Ron; rule 1 in the repo `CLAUDE.md`).** Removed from all
  five PSoC trees in R12-26-5 after it hung a radio; ms-sdr 3.245+ ignores `CW_CARRIER` on a PSoC radio.
  Only the Black Pill firmware (3.25 and later) still has it. The rest of this entry is about that.
- **Stored CW carrier, Black Pill only (Pi servers since R11-25-1):** `CW_CARRIER=1;` in `~/.local/mscc/mscc.ini`, hand-edited
  (Ron 2026-11-25: no MSCC Init checkbox for now). proficio had it on (=1) until 2026-12-26, now 0.
  **Since ms-sdr 3.233 / Windows 3.237 (Ron 2026-12-13): `=1` = CW mode only** (ms-sdr sends trans 0x15 1/0
  on mode change, recv stays off); `=2` = all modes as before, for the Zero (zero2 set to 2 on 12-13,
  backup mscc.ini.bak-20261213). Same day, Pi trans 3.170 + ms-sdr 3.233 (from Windows trans
  3.172-3.181 / ms-sdr 3.236-3.237): server VOX (0xD6), Phones auto level + drive 1.0, full-duplex
  mic stream never stopped by CW carrier, no restart on a repeated same-mic audio device, clean
  exit, TXDIAG log line at key-up. Source on V:, test-built in /tmp on proficio; Ron builds/installs.
- **Parked:** NR warble fix (Ron 2026-11-01: leave it, NR works well; lower level = less
  warble). Sync AM (off the list). Complex Goertzel for FREQ CAL and FM transmit (future ideas,
  see `CLAUDE-history.md`, 2026-11-15). CW ramp length by speed (Ron 2026-11-02, just a thought): the key
  delay (20-40 ms) already shows each element's length ahead, so the ramp could be chosen per
  element (longer normally, shorter only for very short elements/spaces), any key, no speed
  needed. Details + pill TX underrun while keyed (fix only if one shows up): `CLAUDE-history.md` (2026-11-15, part 3).

Old history (resume points before 2026-10-31 afternoon, dated change logs, closed items) is
in `rpi/CLAUDE-history.md`. Grep it for earlier work on a topic; don't read it whole.


## Architecture (per Ron)

WPF client (Windows) <-> **ms-sdr** (controller, UDP :8888) <-> **sdrcore-recv** (:9000)
and **sdrcore-trans** (:9200). ms-sdr is the only interface between the client and the
two DSP cores. ms-sdr is also the **radio controller** (talks to the radio hardware
directly; CAT, USB, keyer code live there). Other ports in ms-sdr `port_defines.h`:
8889 MSCC, 9600 panadapter, 9700 spectrum, 9800 waterfall.
Remote audio: client mic -> sdrcore-trans UDP 9101 (MSA1); sdrcore-recv -> client
phones UDP 9100 (MSA1). CW is not part of remote audio.

## Build (on the Pi, arm64)

```bash
cd rpi/SDRcore-recv-linux  && make clean BINDIR=/tmp/msbuild && make BINDIR=/tmp/msbuild
cd ../SDRcore-trans-linux  && make clean BINDIR=/tmp/msbuild && make BINDIR=/tmp/msbuild
cd ../ms-sdr-linux         && make clean BINDIR=/tmp/msbuild && make BINDIR=/tmp/msbuild
```

Without `BINDIR`, `make` installs to `~/mscc/` (replaces the running binary) and `make clean`
DELETES the installed server (happened 2026-11-14, recv). Ron builds for real himself.
See also `rpi/mscc-deb/BUILD-SERVERS-ON-PI.md`.
Syntax check on Windows: WSL `Debian` has gcc. Use `-iquote sources -idirafter sources`
(plain `-I sources` pulls in the Windows `pthread.h` and fails).

## Ron confirmed (not issues)

Overdrive code is legacy, ignore it. CW carrier is generated continuously (keyed
elsewhere). No thread locking is fine (works for years).
CW snap (ms-sdr `cw-snap.c`, recv `CMD_CW_SNAP_*`) is not in the client yet and never
runs during FREQ CAL (Ron 2026-09-27). Image check can't overlap FREQ CAL either (client
blocks it). So the `doRxCalibrate` static-index overrun (count change mid-fill) can't happen.
FREQ CAL saturation fix + #5 fixes (2026-09-27), complex Goertzel idea + limit wording (Ron OK'd 09-29),
FM transmit plan (future, 6 steps) and the DC blocker (done 2026-10-04): moved word for word to
`CLAUDE-history.md` (2026-11-15 section).

