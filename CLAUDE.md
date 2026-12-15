# CLAUDE.md: shared working rules (mscc-station)

Claude Code loads this file in every session in this repo, for Ron (W4MMP) and for Stew (N8VET).
The rules are the same for both. "The owner" below means whoever is running the session.
Machine-specific notes stay in the folder files: `rpi/CLAUDE.md` (Ron's Pi / STM32 work) and
`mscc-ui/windows-work-tree/CLAUDE.md` (Stew's Windows work). Grok follows `AGENTS.md`.

## Keywords

| The owner says | Claude does |
|---|---|
| "build", "build R...", "make the installer" | Builds only. Installers go into `installers/`. Nothing is committed, pushed or published. |
| "update the notes" | Edits the notes only. No commit. |
| **"cut release"** | Runs the checklist below: installers, docs, one commit, push, GitHub Release. (Was "finished" until 2026-11-27; "finished" is now a normal word, not a keyword.) |
| "stop" | Stops at once. |

**Pull first.** Before starting any new work, run `git pull --rebase --autostash` and tell the
owner what came in (who, when, one line each). Run `git fetch` again before the push at
"cut release"; if the other person pushed meanwhile, rebase and rebuild whatever their changes touch.

**Nothing goes into git before "cut release"**, notes included. Don't ask "shall I commit?" after
each step; the owner says "cut release" when the job is done.

## Working style

- Short, plain answers. Say what was checked and what wasn't.
- **Ask before editing:** give the diagnosis and the proposed fix, and edit once the owner says OK.
- One commit per release, with `git add` of specific paths only (other people and tools work
  in this repo too).
- READMEs, how-tos and notes for the other person: the command first, then plain instructions.
- Notes for the other person go in `.mscc-coord/NOTE-FOR-STEW-*.md` / `NOTE-FOR-RON-*.md`. Word
  them as facts and options.

## Keep the trees in step

The Pi and Windows servers do the same job and are kept functionally identical (since 2026-11-10).

- **A server change (ms-sdr, recv, trans) goes into every server tree in the same step**, not at
  "cut release":
  - Pi: `rpi/ms-sdr-linux`, `rpi/SDRcore-recv-linux`, `rpi/SDRcore-trans-linux`
  - Windows: `mscc-ui/windows-work-tree/ms-sdr-MKII`, `.../SDRcore-recv`, `.../SDRcore-trans`
- Platform code stays different (USB, sockets, paths, audio device discovery).
- **Clients have separate owners (2026-11-28, Stew OK'd):** the WPF client
  (`mscc-ui/windows-work-tree/mscc-mscc/mscc-new`) is Ron's; Avalonia is Stew's, in his own repo
  (https://github.com/N8VET/multus-mscc; removed from this repo 2026-12-04).
  A change in one does not have to go into the other. Each has its own copy of `MSCC.Core`;
  protocol files (opcodes, `Protocol/KenwoodTs2000.cs`) must still agree with the servers.
- Bump the version of every server whose code changed, in every tree.

## Versions

- Version numbers live only in the **Software Versions Addendum**
  (`docs/manuals/MSCC-Software-Versions-Addendum.md` + `.pdf`). Guides say "see the Software
  Versions Addendum" and never carry version numbers in their text.
- Windows ms-sdr bumps its own `VERSION_MINOR` on every build (pre-build event). Pi ms-sdr does not
  (since 2026-12-01): raise it by hand once per change (`make bump-version`). recv / trans:
  `VERSION_MINOR` in `sources/extern.h`, bumped by hand.

## "Cut release" checklist

**ONE release, whoever cuts it (Ron 2026-11-30).** There is only ever one release package. Ron's
releases and Stew's releases use the same routine (below) and carry everything current from
both sides in the same release:
- Ron's: the Windows installer with the WPF client, the Pi `mscc` .deb and the Pi Zero .deb.
- The Windows servers and PSoC firmware are ours since R12-11-0 (Ron 2026-12-11).
- **No Avalonia in a release (Ron 2026-11-30).** No Pi `mscc-avalonia` .deb, no Windows or Ubuntu
  Avalonia files, no Avalonia rows in the version table, Downloads lines or the Addendum installer
  list. Avalonia is not built or attached at "cut release".
- Whatever the other side has not changed is carried over unchanged from the last release (the
  same files, marked "unchanged" in the version table). Never a separate release for "my part".
- **No Ubuntu in a release (Ron 2026-12-04):** the Ubuntu files were removed from this repo.

0. **Windows servers and PSoC firmware are ours (Ron 2026-12-11, from R12-11-0):** the Windows
   servers are built from `mscc-ui/windows-work-tree`, the PSoC firmware from `radio-psoc-firmware`
   (each tree's `Release/` holds the newest version as `-WinUSB` and `-Zadig` files; after a
   Creator build run `python radio-psoc-firmware/build-zadig.py all`, see its README). Stew's builds in his
   repo (https://github.com/N8VET/multus-mscc) are no longer taken. How-to: `rpi/CLAUDE.md`. Never
   take the original (stock) firmware. The release notes and the Addendum say which parts changed
   or "unchanged", and which firmware is not yet tested on a radio.
1. **Pi ms-sdr version.h:** raised by hand in the repo once per change (a Pi build no longer
   changes it); check that the built ms-sdr reports the same number.
2. **Installers** for whatever changed (an unchanged one is reused and marked "unchanged"):
   - Windows: servers and PSoC firmware in place (step 0), build the client, run
     `pwsh mscc-ui/installer/windows/stage.ps1`,
     set `AppVersion` and `SetupFileName` in `MSCC.aip`, run
     `"C:\Program Files (x86)\Actual Installer\actinst.exe" /S MSCC.aip` -> `installers/windows/`.
     - **Virus check (Ron 2026-11-30):** the installer is not signed, so scan it before the release:
       `& "$env:ProgramFiles\Windows Defender\MpCmdRun.exe" -Scan -ScanType 3 -File <installer.exe> -DisableRemediation`
       (PowerShell). It must say "found no threats"; if not, stop and tell the owner. The release
       notes get one line: "Windows installer scanned with Windows Defender (definitions <date>):
       no threats." (date from `(Get-MpComputerStatus).AntivirusSignatureLastUpdated`). Nothing is
       uploaded to VirusTotal or any other site unless the owner says so.
     - **Client number = R number** (R11-19-1 -> 11.19.1). `ClientVersion.txt` counts itself on
       every build: the first build of a day gives M.D.0, each later build +1. **Build the client
       once** per R number (a second build bumps it again); if the number is off, set
       `ClientVersion.txt` to one less and build once more. For a number-only build that leaves
       `C:\mscc-net9` alone: `dotnet build MSCC.Wpf.csproj -c Release -p:CustomAfterMicrosoftCommonTargets=<file>`,
       where the file holds `<Project><Target Name="CopyToMsccNet9" /></Project>`.
     - **stage.ps1 copies the client from the local WPF build.** Afterwards run
       `git status mscc-ui/installer/windows/payload` and look: only the files that belong in this
       release may change. If the payload already had a newer client or servers (the other person's
       pushed build), restore those payload files from git.
   - Pi: new server binaries into `rpi/mscc-binaries/`, bump `Version:` in
     `rpi/mscc-deb/packaging/DEBIAN/control`, build the .deb, compare it file by file with the last
     one -> `installers/rpi/` (old one to `installers/rpi/old/`). No `mscc-avalonia` .deb (no
     Avalonia in a release).
     - **Pi Zero 2 W .deb, every release:** `rpi/mscc-zero/make-zero-deb.sh <mscc_VER_arm64.deb> 1`
       (WSL; N = 1 for a new mscc version, +1 for a rebuild) -> `installers/rpi/zero/`. Against the
       normal .deb only control, conffiles, the PipeWire .conf, MSCC Init `devices.py` and the
       postinst differ (2 files more).
     - **Virus check of the Pi packages (Ron 2026-11-30):** in any Linux shell with `dpkg-deb`
       (WSL, Ubuntu or a Pi; ClamAV: `sudo apt install clamav clamav-freshclam` once),
       `bash rpi/mscc-deb/scan-debs.sh <mscc .deb> <Zero .deb>` (ClamAV; run
       `sudo freshclam` first for fresh definitions). Each must say "no threats"; if not, stop and
       tell the owner. Release notes line: "Pi packages scanned with ClamAV (definitions <date>): no
       threats." (the date is in the first line the script prints).
     - **File-by-file check:** unpack both (`dpkg-deb -R old.deb old`, `dpkg-deb -R new.deb new`),
       md5sum every file, diff the lists. Only the expected files may differ (control, the changed
       servers, firmware), and the file count stays the same unless a file was meant to be added.
3. **Docs:** the Addendum (`python docs/manuals/make-addendum-pdf.py`, keep it to 2 pages), the
   Updating Firmware guide if a firmware tool or step changed (`python docs/manuals/make-addendum-pdf.py MSCC-Updating-Firmware.md`),
   `installers/windows/CHANGELOG.md`, `installers/windows/INSTALL.md`, `installers/rpi/INSTALL.md`,
   and the folder notes (`rpi/CLAUDE.md` / `mscc-ui/windows-work-tree/CLAUDE.md`).
4. **One commit, then push.** The message says what changed. No "With Stew" list and no notes
   for Stew (Ron 2026-12-04).
5. **GitHub Release** `R<month>-<day>-<n>` (e.g. R11-13-2):
   `gh release create R.. --title R.. --target main --notes-file notes.md <installers>`.
   **Every release carries ALL the installers** (Ron and Stew, 2026-11-19), changed or not: the
   Windows installer, the Pi (arm64) `mscc` .deb and the Pi Zero 2 W
   `mscc_<ver>+zero<N>` .deb, and the 32-bit .debs (one release, see the top of this checklist). No Avalonia files (Ron 2026-11-30). The top release is always the complete current set. Notes start with a short **version table** (each package, its version, changed or
   unchanged), then what changed, then **"Downloads: which file do I need?"** (one line per file, what
   computer it's for), then the links. **Then "Earlier releases" (Ron 2026-12-15):** the "What
   changed" of every earlier release, newest first, carried forward from the previous release's
   notes, so users keep the whole history although only two releases stay on GitHub. GitHub caps
   the notes at 125,000 characters: when they get near it, cut the oldest and link to
   `installers/windows/CHANGELOG.md` for the rest. Links:
   [Windows install guide](https://github.com/w4mmp-ron/mscc-station/blob/main/installers/windows/INSTALL.md) ·
   [Raspberry Pi install guide](https://github.com/w4mmp-ron/mscc-station/blob/main/installers/rpi/INSTALL.md) ·
   [Software versions (PDF)](https://github.com/w4mmp-ron/mscc-station/blob/main/docs/manuals/MSCC-Software-Versions-Addendum.pdf) ·
   [Documentation](https://github.com/w4mmp-ron/mscc-station/blob/main/docs/manuals/README.md)
   (the user documentation page: every guide, one line each; add new guides to it).
   Use links, not repo paths (people on the release page have no repo). Check the uploaded sizes.
   **Keep only the newest release and one earlier one** as the fallback: after publishing, delete
   the older releases (`gh release delete R.. -R w4mmp-ron/mscc-station --yes`; keep the git tags,
   so an old version can still be rebuilt from the repo).

If nothing installable changed, "cut release" is just the commit and push; no new release.

**Installers are not in git** (`.gitignore`); people download them from
<https://github.com/w4mmp-ron/mscc-station/releases>.

## Never commit

- The Visual Studio build bookkeeping files in `mscc-ui/windows-work-tree`
  (`.tlog`, `.recipe`, `.iobj`, `.ipdb`, `.lastbuildstate`). They change at every build.
- Installers (`installers/windows/*.exe`, `installers/rpi/*.deb`).

## Build notes

- **Windows servers:** VS 2022 MSBuild, Configuration `MFC`; ms-sdr Platform `Win32`, recv / trans
  `x86`. Output: `mscc-ui/Release/windows-wpf/`.
- **Pi servers:** the Makefiles install into `~/mscc` (`BINDIR`); use `BINDIR=/tmp/...` for a test
  build. They don't track header files: after a header change (e.g. a version bump in
  `extern.h`), run `make clean` first.
- **Actual Installer:** run actinst from **PowerShell** (Git Bash turns `/S` into a path and the GUI
  opens). If it sits at 0 % CPU with no .exe, it's showing a hidden "subscribe to our newsletter?"
  box: answer No. Keep `MSCC.aip` at one UTF-8 BOM (a doubled BOM makes actinst exit 1).
- **`MSCC.aip` settings (don't guess them):** `UpgradeMode` must stay **0** (at 2 the installer
  refuses a fresh install: "This update program cannot continue"). `IfInstalled=2` = install over
  the old version without asking (0 = ask to uninstall, 1 = uninstall silently, 4 = ask the user).
  `Uninstall=1` + `ShowAddRemove=1` = uninstaller + Apps & features entry (settings in
  `%LOCALAPPDATA%\MSCC-NET9` are kept). Before changing any key, look it up in Actual Installer's
  help (`hh.exe -decompile` on its `Help.chm`), and test a fresh install, an install over it, and
  an uninstall.
- **Pi .deb from Windows:** build from a /tmp copy in WSL Debian, with CR stripped from text files
  (not from `.hex` / `.cyacd`).
