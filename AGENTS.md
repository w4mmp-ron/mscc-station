# AGENTS.md — Grok instructions (this repo)

Grok loads this file at the repo root. Follow it on **every** host. Details live in the linked docs; do not invent a second protocol.

**Canonical GitHub:** https://github.com/w4mmp-ron/mscc-station  
**Do not use:** `MSCC-Grok-Build` (stale tree).

On start: `git pull`, then read [`handoff.md`](handoff.md). If `.mscc-coord/COMMANDS.yaml` has work for this host, follow **MSCC coord** below.

**Note:** Ron pushes to `main`; always pull first (unless your orders say not to pull for that task).

---

## Shared rules with Ron and Stew ("cut release", releases)

These are the same rules Ron's and Stew's Claude follow. The full text is in the repo-root
[`CLAUDE.md`](CLAUDE.md); read it before any build or release. If this file and `CLAUDE.md`
disagree on these points, `CLAUDE.md` wins.

**Keywords**

| The owner says | Do |
|---|---|
| "build", "build R...", "make the installer" | Build only. Installers go into `installers/`. Nothing is committed, pushed or published. |
| "update the notes" | Edit the notes only. No commit. |
| **"cut release"** | Run the "Cut release" checklist in `CLAUDE.md`: installers, docs, one commit, push, GitHub Release. |
| "stop" | Stop at once. |

- **Pull first:** `git pull --rebase --autostash` before new work; `git fetch` again before the
  push. If someone pushed meanwhile, rebase and rebuild whatever their change touches.
- **Nothing goes into git before "cut release"**, notes included. Then **one commit**, with
  `git add` of specific paths only (other people and tools work in this repo).
- **Versions** live only in the Software Versions Addendum
  (`docs/manuals/MSCC-Software-Versions-Addendum.md` + `.pdf`, keep it to 2 pages). Guides never
  carry version numbers.
- **Release number** `R<month>-<day>-<n>`. Every Windows installer gets a new R number, and the
  WPF client version is set to match it (R11-19-1 -> client 11.19.1).
- **Server trees in step:** a server change goes into every server tree. On a non-Pi host the Pi
  part is a note for Ron, not an edit (see Hard don'ts).
- **Who owns what (2026-11-28):** the WPF client (`mscc-ui/windows-work-tree/mscc-mscc/mscc-new`)
  is Ron's; Avalonia, the Windows servers and the Ubuntu servers are Stew's. Ron's releases put
  Stew's pushed Windows server builds in as they are (never rebuilt); Stew's releases put Ron's
  pushed WPF and Pi builds in as they are.

**ONE release, whoever cuts it (Ron 2026-11-30).** There is only ever one release package. Ron's
releases and Stew's releases use the same routine (below) and carry everything current from
both sides in the same release:
- Ron's: the Windows installer with the WPF client, the Pi `mscc` .deb and the Pi Zero .deb.
- Stew's: the Windows servers (inside the Windows installer) and the Ubuntu servers, when Stew is
  ready to ship them.
- **No Avalonia in a release (Ron 2026-11-30).** No Pi `mscc-avalonia` .deb, no Windows or Ubuntu
  Avalonia files, no Avalonia rows in the version table, Downloads lines or the Addendum installer
  list. Avalonia is not built or attached at "cut release".
- Whatever the other side has not changed is carried over unchanged from the last release (the
  same files, marked "unchanged" in the version table). Never a separate release for "my part".
- When Stew ships Ubuntu packages, they go in this same release (table rows + Downloads lines);
  until then a release has no Ubuntu files.

**How a release is cut (the steps in `CLAUDE.md`, short form)**

1. Pull. Pi servers changed: their binaries go into `rpi/mscc-binaries/`, `Version:` in
   `rpi/mscc-deb/packaging/DEBIAN/control` +1, build the `mscc` .deb, then the **Zero** .deb from it
   (`rpi/mscc-zero/make-zero-deb.sh <mscc .deb> 1` -> `installers/rpi/zero/`). Old .debs go to
   `installers/rpi/old/`.
2. **Check each new .deb file by file** against the last one (`dpkg-deb -R` both, md5sum every
   file, diff): only the control file and the changed programs may differ, same file count.
   **Virus check:** `bash rpi/mscc-deb/scan-debs.sh <mscc .deb> <Zero .deb>` (ClamAV, in any Linux
   shell with `dpkg-deb`: WSL, Ubuntu or a Pi; after `sudo freshclam`) must say "no threats" for each; release notes line "Pi packages scanned with
   ClamAV (definitions <date>): no threats."
   If `clamscan` is missing there, install it first, once (Debian / Ubuntu / Pi OS / WSL):
   `sudo apt install clamav clamav-freshclam`, then `sudo freshclam` (about 200 MB of definitions).
3. Windows: the WPF client number = the R number (`ClientVersion.txt` counts up on every build:
   the first build of a day gives M.D.0; build once per R number). `stage.ps1`, then
   `git status mscc-ui/installer/windows/payload`: only this release's files may change (restore
   the rest from git). `AppVersion` + `SetupFileName` in `MSCC.aip`, then actinst **from
   PowerShell** (`/S`); if it sits at 0 % CPU it is showing a hidden "newsletter?" box: answer No.
   Then the **virus check** (the installer is not signed): `MpCmdRun.exe -Scan -ScanType 3 -File
   <installer.exe> -DisableRemediation` (Windows Defender, PowerShell) must say "found no threats";
   the release notes get "Windows installer scanned with Windows Defender (definitions <date>): no
   threats." Never upload it to VirusTotal or elsewhere unless the owner says so.
4. Docs: the Addendum (+ PDF, 2 pages), `installers/windows/CHANGELOG.md`, both `INSTALL.md`.
   No Avalonia packages are built or attached (no Avalonia in a release, Ron 2026-11-30).
5. One commit (specific paths), push, GitHub Release with all installers (below), delete older
   releases. No "With Stew" list in the commit message and no notes for Stew (Ron 2026-12-04).

**GitHub Release layout (Ron and Stew agreed 2026-11-19)**

1. **Every release carries ALL the installers**, changed or not: the Windows installer, the Pi
   (arm64) `mscc` .deb, and the Pi **Zero 2 W** `mscc_<ver>+zero<N>_arm64.deb`
   (since 2026-11-26), plus Stew's Ubuntu server files once he ships them. No Avalonia files (Ron
   2026-11-30). The newest release is always the complete current set.
2. **The notes start with a short version table** (each package, the computer it's for, its
   version, changed or unchanged), then what changed, then **"Downloads: which file do I need?"**
   (one line per file), then links to the Windows and Pi install guides and the Addendum PDF.
   Use links, not repo paths. Downloads lines: Windows PC = client + servers + firmware, installs
   over, settings kept; `mscc_*.deb` = Raspberry Pi 4 / 5, required; the Zero .deb = Pi Zero 2 W
   without a sound card, use it instead of `mscc_*.deb`.
3. **Check the uploaded file sizes** against the local files.
4. **Keep only the newest release and one earlier one.** After publishing, delete every older
   release, whoever made it: `gh release delete R.. -R w4mmp-ron/mscc-station --yes`. Keep the
   git tags (no `--cleanup-tag`), so an old version can be rebuilt from the repo.

Command: `gh release create R.. -R w4mmp-ron/mscc-station --title R.. --target main --notes-file notes.md <all installers>`.

**Ubuntu .debs:** none until Stew ships them (Stew, 2026-11-25); when he does, they go in the one
release with everything else (see ONE release above), not in a release of their own.

---

## Current work

**Current state (Ron, 2026-12-04). Read this before the older notes below.**

- Stew works in his own GitHub repo now. No notes, coord commands or "With Stew" lists
  for Stew in this repo. Do not write `.mscc-coord/NOTE-FOR-STEW-*` files.
- WPF client is Ron's. Released in R12-04-1 as 12.4.1 (`ClientVersion.txt`; same code as 12.4.0).
- Windows servers in our installer: Stew's newest built ones, taken from his release installer
  in https://github.com/N8VET/multus-mscc (never rebuilt here). R12-04-1: ms-sdr 3.220,
  recv 3.158, trans 3.162.
- Pi `ms-sdr` server: 3.229, released in R12-04-0 (mscc 1.0.116). At client connect it sends
  the power.ini levels (USB, CW, TUNE, AM, FM).
- 32-bit Pi servers are built on mscc-zero2 (32-bit Trixie); squireoaks is no longer used.
  The 32-bit packages are for Trixie only.
- WPF changes in this commit (2026-12-04):
  - Remote AF: the mic uses the server's IPv4 address; a mic failure shows in the Remote AF log.
  - Log: the repeating quiet SWR-fault opcode 0x0B line is no longer logged.
  - FM power from the server is shown (new opcode case CMD_SET_FM_POWER).
  - Favorites: double-click (or Enter) recalls; RECALL button removed; FM tone and SIMPLEX
    are saved (fields 9 and 10; old 8-field lines still load); new Tone column.
  - Remote AF: named setups (`MSCC_RemoteSetups.ini`): SAVE, SAVE AS, DELETE.
  - SAVE TO SKIN moved from Settings to the S/W window; it saves into the skin that is on.
  - Split: right-click SPLIT = QUICK SPLIT (B = A + offset, one offset for all modes,
    `QUICK_SPLIT_HZ`, default 1000) and the offset list. Red "TX" on VFO B while split.
  - XFC: right-click VFO B while split is on = listen on VFO B (amber frame and "XFC");
    the wheel tunes B; right-click again = back to A.
  - Band stack (Icom style): 3 registers per band per VFO (`<BAND>_R1_FREQ` .. `_R3_CWFILTER`
    in `MSCC_LastUsed.ini` / `MSCC_LastUsed_VFOB.ini`). Same band button again = next
    register; right-click a band button = the 3 registers and Clear. GEN and CAT: no stack.
- Avalonia: none of the above is in Avalonia. No Avalonia in a release (Ron 2026-11-30).
- Open (Ron's list): WPF firmware update window (on hold); Pi: desktop setup (X11, VNC,
  1080p headless) in the `mscc` package.

**Active — cmd-121b (windows-shack / Shack):** Avalonia SWR fault popups, from Stew's test after cmd-121 (Build 3b22a9f6, report ed83a81a). Two WiFi meters (LF and HF) were on and ms-sdr listened to both, so the fault flapped once a second and each new fault opened another modal popup (~20) that blocked MSCC and its RESET. Fix: one non-modal SWR fault popup per latch, never stacked; later fault messages update the status line only; a new popup only after a confirmed clear (3 s of fault=0 from the active meter). Active meter only: SWR_METER_IP in the server mscc.ini (existing key, WindowsSwrIniSync) plus a client-side IP filter on the relayed 0x0F. Closing the popup or RESET clears the latch and TX lock only when the meter reports no fault; otherwise status `Reset the SWR meter`. RESET uses existing means only (HTTP /api?action=reset to the active meter IP, else CMD_SWR_METER_RESET 0x2E); the red RESET stays on the meter for the whole latch. Files: Avalonia/src/MSCC.Avalonia (MainViewModel.cs, MsccDialog.cs, Services/WindowsSwrIniSync.cs, MainWindow.axaml meter binding) and MSCC.Core UdpRadioService.cs/IRadioService.cs (filter property only, no protocol change). Not UiChromeTheme.cs, no server change, no WPF, no installer or release, Avalonia stays 1.8.0. Brief: `.mscc-coord/cmd-121b-avalonia-swr-fault-popup.md`. Build commits, publishes and deploys, writes and commits `.mscc-coord/cmd-121b-report.md`, replies with the hash and path only; Stew pushes. Never run a server exe, Avalonia or Connect on Shack, and never touch `C:\mscc-net9`, `mscc-ui/Release/windows-wpf`, the `.aip` files or any `%LocalAppData%` folder (tests use `%TEMP%`). Leave rpi/, Solidus/, installers/ tracked files, linux/, WPF and the server sources alone.

**Standing rule — every Windows Avalonia brief ends with** (from `Avalonia\`, after the commit): `powershell -ExecutionPolicy Bypass -File .\publish-for-windows.ps1` then `powershell -ExecutionPolicy Bypass -File .\deploy-to-working-folder.ps1`, so `C:\mscc-avalonia` matches the commit (Stew, 2026-11-29). Stop and report if either fails or a process is running from `C:\mscc-avalonia`; never kill it.

Older notes below are stale as of 2026-10-07. Check `.mscc-coord/COMMANDS.yaml` and [`handoff.md`](handoff.md) for historical open / pending items.

**Pending (no orders yet):** Ubuntu amd64 kit rebuild (recv DC blocker + full FFT 3.143, 800-bin fix, Avalonia CW PHONES removal are in source but not in `installers/linux/`); port the Pi largest-bin spectrum change to Windows / Ubuntu recv; USB-on-load LAST_MODE fix; CAT MD mode map bug on the Linux server and CAT mode-set parity; FM unfinished; DIG-CW design; FREQ CAL progress bar reset; client ask if FW missing; LAST_HF/LF digi defaults; EVENT logging cleanup; TX IQ phase (back-burner).

**On hold:** cmd-034 clear-on-TX + fixed 2:1 fill.

**Current kits:** see the Software Versions Addendum (`docs/manuals/MSCC-Software-Versions-Addendum.md`) and the newest release at <https://github.com/w4mmp-ron/mscc-station/releases>.

## Who / where

| Person | Focus |
|--------|--------|
| **n8vet (Stew)** | Avalonia, Windows servers, Ubuntu amd64 kit (own repo since 2026-12-04) |
| **Ron** | WPF client, Pi servers + packaging (`rpi/`), Solidus |

| Host id | Machine | Checkout |
|---------|---------|----------|
| `ubuntu-stew` | stew-HP-Notebook | `/home/stew/Documents/GitHub/mscc-station` |
| `windows-new-hp` | NEW-HP-LAPTOP | `C:\Users\n8vet\OneDrive\Documents\GitHub\mscc-station` |
| `windows-shack` | Shack | `C:\Users\n8vet\OneDrive\Documents\github\mscc-station` |
| `rpi` | raspberrypi | `/home/pi/src/mscc-station` |

Prefer **one Grok Build at a time**.

---

## Trees (do not mix)

| Tree | Role |
|------|------|
| `linux/` | Ubuntu x86_64 servers / helpers. **Edit here** for this laptop. |
| `rpi/` | Pi arm64 source of truth. **`rpi` host only** — read-only on every other host (see Hard don’ts). |
| `mscc-ui/` | WPF + Avalonia + `MSCC.Core` |
| `installers/{linux,rpi,windows}/` | Current kits for GitHub web |
| `linux-build/` | Ubuntu scripts (`mscc-linux.sh`, UI publish/deb, `drop-installers.sh`) |

- Ubuntu ELFs → `$HOME/mscc`. **Never** copy x86 binaries into `rpi/mscc-binaries/`.
- Cross-arm64 UI/servers on this laptop: `linux-build/mscc-ui-arm64.sh`, `linux-build/cross-arm64.sh`. Use `pwd -P` (symlink `~/mscc-station` vs `Documents/GitHub` breaks Avalonia XAML publish).
- Persist radio `AUDIO_DEVICE` **0/1** only (never boot 2/3).

---

## Installer drop (required)

When a kit is built, copy the newest file into `installers/<platform>/` and add an entry to that folder's `CHANGELOG.md` (windows / linux). History stays in the builder folder.

```bash
./linux-build/drop-installers.sh          # all three
./linux-build/drop-installers.sh linux
```

| Platform | Current kit | History |
|----------|-------------|---------|
| Ubuntu | `installers/linux/` (+ `CHANGELOG.md`) | `linux/mscc-deb/`, `mscc-ui/Release/avalonia/x86_64/` |
| Pi | `installers/rpi/` | `rpi/mscc-deb/`, `rpi/mscc-init-gui/`, `rpi/mscc-portaudio/` |
| Windows | `installers/windows/` (+ `CHANGELOG.md`) | `mscc-ui/Release/windows-wpf/` |

---

## MSCC coord (Build Commander)

**Standing instructions for every host live in this `AGENTS.md`.** Overseer (Build Commander) updates this file and `.mscc-coord/` when goals change. You do **not** need a push/pull on every ACK.

### Sync policy (important)

| When | What to do |
|------|------------|
| **Overseer publishes orders for this host** | Orders are written **on this machine’s checkout first** (no pull required to start). ACK in local `status/<host>.md`. |
| **After real code / kit changes** | Commit on this host. Push (or Norman pushes). **Then** other hosts `git pull` to catch up. |
| **Start of a work session on a non-target host** | `git pull` once if you need the latest bus/code from a push. |
| **During ACKs / status notes** | Update **local** `.mscc-coord/status/<your-host-id>.md` only. **Do not** commit, push, or pull just for status. |
| **Do not edit** | `COMMANDS.yaml`, `OVERSEER.md`, or another host’s status (Overseer owns those). |

### Per-command loop

1. Read this file (**Current work** + this section), then `.mscc-coord/OVERSEER.md` + `COMMANDS.yaml` if present.
2. If a command `target` includes this host (or `all`) and you have not finished that `id`:
   - Update **only** `.mscc-coord/status/<your-host-id>.md`: `accepted` → `running` → `done` or `blocked`.
   - Do **not** edit `COMMANDS.yaml`, `OVERSEER.md`, or another host’s status file.
3. Blocked = hardware, credentials, or a human decision — write a short reason. Do not change radio/UDP protocol without an overseer command.
4. Full protocol: `.mscc-coord/README.md`.

---

## Hard don’ts

- **Don’t touch `rpi/`.** No edits, builds into, commits, merges, or conflict
  resolution in `rpi/` from `windows-new-hp`, `ubuntu-stew`, `windows-shack` or any
  other non-Pi session. Only the `rpi` host changes `rpi/`. Pi work needed for a
  Windows/Ubuntu change → write it up as a note for the `rpi` host; don't patch it.
  A merge that touches `rpi/` → stop and ask.

- Don’t `apt install` `*_arm64.deb` on Ubuntu (except `mscc-init-gui_*_all.deb`).
- Don’t copy Ubuntu `$HOME/mscc` into `rpi/mscc-binaries/`.
- Don’t persist opcode 2/3 as radio boot mode.
- Don’t reuse opcode `0x0E` (Solidus).
- Don’t touch `Solidus/` from non-Pi hosts (Ron's work).
- Ask before destructive git / force-push.

