# Where MSCC things live

A plain map for Stew (and anyone following along). Last surveyed 2026-11-30 (America/New_York), on Shack and stew-HP, without pulling or changing anything.

**The short version:** finished kits that we publish live under the repo-root folder `installers/`. The programs we build live a little deeper in the repo, or in a working folder on the computer. A new top-level `releases/` folder (cmd-129) is meant to *copy* the latest finished files up next to the repo root so you can find them without digging. It does not replace the paths Ron's Windows and Pi installers already use.

GitHub Releases (https://github.com/w4mmp-ron/mscc-station/releases) are what users download. The `.exe` and `.deb` files are **not** kept in git (see `.gitignore`).

## Push and pull rules

- Work on **one computer at a time**.
- **Pull before you start** new work, so you have Ron's latest commits.
- **Commit, then push**, before you switch to the other computer.
- If you and Ron both have new commits, pull first (git will merge), then push. Do not force-push.
- Never commit temporary build junk: `bin/`, `obj/`, `publish/`, Visual Studio `.tlog` / `.iobj` files, or log files.
- Never commit installer `.exe` or `.deb` files. People get those from the GitHub Release page.
- The agreed git folder for **Windows server programs** (ms-sdr, recv, trans) is `mscc-ui/Release/windows-wpf/`. That is the folder the Windows installer reads. Do not commit copies from `windows-avalonia/` unless we have agreed to.

## 1. Windows WPF client (Ron's)

| | |
|---|---|
| **Source** | `mscc-ui/windows-work-tree/mscc-mscc/mscc-new/` (the WPF project). |
| **How to build** | Visual Studio / `dotnet build` of `MSCC.Wpf.csproj`, Release, .NET 9. Ron's "cut release" notes are in repo-root `CLAUDE.md`. |
| **Where the build lands** | `mscc-ui/windows-work-tree/mscc-mscc/mscc-new/src/MSCC.Wpf/bin/Release/net9.0-windows/`. After a full install or a copy, the live copy on the PC is `C:\mscc-net9`. |
| **Which installer** | Actual Installer project `mscc-ui/installer/windows/MSCC.aip`. First run `pwsh mscc-ui/installer/windows/stage.ps1`, which copies the client, the Windows servers, factory files, firmware and tools into `mscc-ui/installer/windows/payload/`. Then Actual Installer is run on that `.aip`. |
| **Extra files packed** | Windows servers and their DLLs (`portaudio_x86.dll`, `pthreadVC2.dll`, `libusb-1.0.dll`), `MsccRemotePhones`, `MSCC-Remote`, `Initialize.bat` and start scripts, `factory/`, Black Pill firmware and flash tools, Keyer firmware and flash tools, PSoC radio firmware, `init-files/`, `utilities/`. |
| **Finished installer** | `installers/windows/mscc-net9-R<month>-<day>-<n>-install.exe`. Not kept in git. Uploaded to the GitHub Release. |

### How to update and release the WPF client (Ron, or whoever cuts the release)

- [ ] Pull first.
- [ ] Build the WPF client once for this R number (the client number must match the R number).
- [ ] Make sure the Windows servers in `mscc-ui/Release/windows-wpf/` are the ones that should ship (Stew builds and pushes those).
- [ ] Run `pwsh mscc-ui/installer/windows/stage.ps1`.
- [ ] Check `git status mscc-ui/installer/windows/payload` — only this release's files should change.
- [ ] Set the version and file name in `mscc-ui/installer/windows/MSCC.aip`, then run Actual Installer from **PowerShell**.
- [ ] Scan the new `.exe` with Windows Defender (see `CLAUDE.md`).
- [ ] Update the Software Versions Addendum and `installers/windows/CHANGELOG.md` / `INSTALL.md`.
- [ ] This is part of the shared "cut release" (one GitHub Release with Windows + Pi, and Ubuntu when Stew ships it). **Avalonia is not attached** to that release (Ron, 2026-11-30).

## 2. Windows Avalonia client (Stew's)

| | |
|---|---|
| **Source** | `Avalonia/` (the single Avalonia tree). Version in the project file stays 1.8.0 unless we agree to bump it. |
| **How to build** | From `Avalonia\`: `powershell -ExecutionPolicy Bypass -File .\publish-for-windows.ps1`. |
| **Where the build lands** | `Avalonia/publish/win-x64/` (needs .NET 9 on the PC) and `Avalonia/publish/win-x64-sc/` (self-contained, the one we use). Then `deploy-to-working-folder.ps1` copies that into **`C:\mscc-avalonia`**. That script today also pulls the Windows servers from `mscc-ui/Release/windows-avalonia/` (this is one reason that folder got messy). |
| **Which installer** | `Avalonia.aip` at the repo root, Source folder `C:\mscc-avalonia`, output name `mscc-avalonia-1.8.0-install`. This is Stew's Avalonia installer, **not** part of Ron's official "cut release". |
| **Extra files packed** | Whatever is in `C:\mscc-avalonia` at install time (the Avalonia program, plus the servers and DLLs that were copied there, plus firmware / factory / utilities if they were deployed). |
| **Finished installer** | `installers/windows/mscc-avalonia-1.8.0-install.exe` (on Shack today). Not kept in git. Not attached to the official GitHub Release. |

### How to update the Windows Avalonia client

- [ ] Pull first.
- [ ] Change the Avalonia source. Do not bump the program version unless we agreed to.
- [ ] Commit the source.
- [ ] Run `publish-for-windows.ps1`, then `deploy-to-working-folder.ps1`, so `C:\mscc-avalonia` matches the commit. Do not point that deploy at `C:\mscc-net9`.
- [ ] Smoke-test from `C:\mscc-avalonia` when you are ready (not during a Build that was told not to Connect).
- [ ] Only build `Avalonia.aip` if you want a fresh Avalonia installer for yourself. It still does not go in the official GitHub Release.

## 3. Windows servers (ms-sdr, recv, trans) — Stew's

| | |
|---|---|
| **Source** | `mscc-ui/windows-work-tree/ms-sdr-MKII/`, `.../SDRcore-recv/`, `.../SDRcore-trans/`. |
| **How to build** | Visual Studio 2022, Configuration **MFC**. ms-sdr platform **Win32**, recv and trans **x86**. |
| **Where the build lands** | The project files already send the programs to **`mscc-ui/Release/windows-wpf/`**. (cmd-125 temporarily sent a copy to `windows-avalonia/` by overriding that folder. That override should not be used again.) |
| **Which installer** | The same Windows installer as the WPF client. `stage.ps1` copies these three programs and their DLLs from `windows-wpf/` into the payload. |
| **Finished form** | The three `.exe` files in `mscc-ui/Release/windows-wpf/` (these **are** committed, so Ron can pick them up). They then ride inside `installers/windows/mscc-net9-R*-install.exe`. |

Current committed programs (cmd-128, not yet on origin at the time of this survey): ms-sdr **3.219**, recv **3.158**, trans **3.162**.

### How to update and ship the Windows servers

- [ ] Pull first.
- [ ] Change the Windows server source (and keep Ubuntu / Pi in step when the change belongs in all three).
- [ ] One official MFC build of each server into `mscc-ui/Release/windows-wpf/` (do not override the output folder).
- [ ] Confirm the version text inside the programs (`MSCC-VERSION ...`) matches `version.h` (ms-sdr auto-bumps on every build).
- [ ] Commit the three `windows-wpf` programs and the matching `version.h`. Do not commit `windows-avalonia` copies.
- [ ] Push. Ron puts them in the next Windows installer as they are (he does not rebuild them). You do not build the installer.

## 4. Ubuntu servers package (`mscc` .deb) — Stew's

| | |
|---|---|
| **Source** | `linux/ms-sdr-linux/`, `linux/SDRcore-recv-linux/`, `linux/SDRcore-trans-linux/`. Package version comes from the Pi control file `rpi/mscc-deb/packaging/DEBIAN/control` (read-only). |
| **How to build** | On stew-HP (amd64): `./linux-build/build-mscc-deb-amd64.sh`. |
| **Where the build lands** | `installers/linux/mscc_<version>_amd64.deb` (today 1.0.112). After `sudo apt install ./that.deb`, the live programs are in **`$HOME/mscc`**. Settings stay in `~/.local/mscc` (the installer does not overwrite existing settings). |
| **What the package includes** | The three servers, PortAudio (Pulse + ALSA) for `/usr/local`, start/stop scripts, desktop menu entries, virtual audio helpers, tty0tty, firmware files, flash tools, MSCC Init and Volume. |
| **Finished package** | `installers/linux/mscc_*_amd64.deb`. Not kept in git. Goes in the official GitHub Release only when Stew is ready to ship Ubuntu. |

### How to update and ship the Ubuntu servers package

- [ ] Pull first (on stew-HP).
- [ ] Change `linux/` (keep versions in step with the Windows / Pi trees when the change belongs in all three).
- [ ] `./linux-build/build-mscc-deb-amd64.sh`.
- [ ] Confirm `mscc status` versions after install (do not Connect during a Build that was told not to).
- [ ] Update `installers/linux/CHANGELOG.md` and `INSTALL.md`.
- [ ] Push the source and notes (not the `.deb`). The `.deb` is attached at "cut release" when you ship Ubuntu.

## 5. Ubuntu Avalonia package (`mscc-avalonia` .deb) — Stew's

| | |
|---|---|
| **Source** | The same `Avalonia/` tree. |
| **How to build** | On stew-HP: put `$HOME/.dotnet` (SDK 9) first on `PATH`, then `pwsh -NoProfile -File Avalonia/build-mscc-avalonia-deb.ps1 -Arch amd64`. |
| **Where the build lands** | `Avalonia/mscc-avalonia_<version>_amd64.deb` (today 1.8.0-1). After install: **`/opt/mscc-avalonia`**, launcher `/usr/bin/mscc-avalonia`, settings in `~/.config/MSCC-Avalonia/`. A copy may also sit in `installers/linux/`. |
| **Finished package** | The `.deb` above. Not kept in git. **Not** attached to the official GitHub Release (no Avalonia in a release). |

### How to update the Ubuntu Avalonia package

- [ ] Pull first on stew-HP.
- [ ] Build with the command above, using the .NET 9 SDK in `$HOME/.dotnet` (the Ubuntu system `dotnet` is 10).
- [ ] Install with `sudo apt install ./Avalonia/mscc-avalonia_*.deb` (a same-version package needs a Debian revision such as 1.8.0-1, or `--reinstall`).
- [ ] Do not commit the `.deb` or `Avalonia/publish/`.

## 6. Raspberry Pi package (`mscc` arm64) — Ron's (documented only)

| | |
|---|---|
| **Source** | `rpi/ms-sdr-linux/`, `rpi/SDRcore-recv-linux/`, `rpi/SDRcore-trans-linux/`. |
| **How to build** | On the Pi: `make` in each tree (programs go to `~/mscc`). Copy the programs into `rpi/mscc-binaries/`, bump `Version:` in `rpi/mscc-deb/packaging/DEBIAN/control`, run `rpi/mscc-deb/build-deb.sh`. Every release also builds a Pi Zero 2 W package with `rpi/mscc-zero/make-zero-deb.sh`. |
| **Finished packages** | `installers/rpi/mscc_*_arm64.deb` and `installers/rpi/zero/mscc_*+zero*_arm64.deb`. Not kept in git. Attached to the official GitHub Release. |
| **Do not** | Copy Ubuntu (`$HOME/mscc`) programs into `rpi/mscc-binaries/`. Those are the wrong CPU. |

## 7. Firmware, keyer, and flash tools

| | |
|---|---|
| **PSoC radio firmware** | Source trees under `radio-psoc-firmware/`. `stage.ps1` copies the newest `.hex` / `.cyacd` into `mscc-ui/installer/windows/payload/PSoC Firmware/`. The Pi / Ubuntu packages also carry firmware under `/usr/share/mscc/firmware/`. |
| **Black Pill** | Images under the Black Pill release folder (see `stage.ps1`). Flash tools in `firmware-programmers/windows/stm32-flash/`. Staged into payload `Black Pill Firmware/`. |
| **Keyer (PIC)** | Images in `keyer-buffer/Release/`. Tools in `firmware-programmers/windows/keyer-flash/`. Staged into payload `Keyer Firmware/`. |
| **Do not** | Invent new firmware paths. `stage.ps1` is the list the Windows installer actually uses. |

## 8. Factory calibration files (the master copy)

| | |
|---|---|
| **Master copy** | Repo-root **`factory/`** (freq, iq, and power, one folder per radio line). This is the copy to edit. |
| **How it is used** | `stage.ps1` copies it into the Windows installer payload. The Windows server build also copies it into `mscc-ui/Release/windows-wpf/factory/`. Ubuntu / Pi packages seed factory files for a new install only. |
| **Copies you will also see** | `mscc-ui/Release/windows-wpf/factory/`, `mscc-ui/installer/windows/payload/factory/`, and (today, untracked leftover) `mscc-ui/Release/windows-avalonia/factory/`. Those should stay in step with the root folder, not be edited on their own. |

## Live folders on the computers (not in git)

These are where the programs *run*, not where we publish them.

| Folder | What it is | What was there on 2026-11-30 evening |
|---|---|---|
| `C:\mscc-net9` | WPF + servers after a Windows install (or a manual copy). Never let a Build write here unless the brief says so. | Servers are still the mid-November ones (before cmd-125 / cmd-128). The new 3.219 / 3.158 / 3.162 programs are in the repo `windows-wpf` folder, not yet in this live folder. Older backup copies of servers are also sitting here. |
| `C:\mscc-avalonia` | Daily Avalonia folder. Filled by `deploy-to-working-folder.ps1`. | Avalonia client from 2026-11-30 11:09, and the cmd-125 servers (3.218) from 13:41. |
| `$HOME/mscc` (stew-HP) | Ubuntu servers after `apt install` of the `mscc` package. | 1.0.112, programs dated 2026-11-30 14:34–14:35 (ms-sdr 3.216, recv 3.158, trans 3.164). |
| `/opt/mscc-avalonia` (stew-HP) | Ubuntu Avalonia after `apt install`. | Package `mscc-avalonia` 1.8.0-1. |
| `~/.local/mscc` (stew-HP) | Server settings and calibration. The package must not overwrite these. | Intact as of the cmd-127 review. |

## Clutter and risks noticed in this survey

- **Two "Windows server" folders.** The installer and `stage.ps1` use `windows-wpf/`. Stew's Avalonia deploy script still reads `windows-avalonia/`. That split is the main reason leftover programs and a spare `factory/` folder keep showing up as dirty files on Shack.
- **The installer payload is behind the repo programs.** `mscc-ui/installer/windows/payload/` still has the mid-November servers. `windows-wpf/` has 3.219 / 3.158 / 3.162. The payload is only refreshed when someone runs `stage.ps1` (normally at "cut release").
- **Several Actual Installer project files.** The one Ron uses is `mscc-ui/installer/windows/MSCC.aip`. On this tree it points at a folder on *Ron's* computer (`C:\Users\Ron\.grok\worktrees\...`). The repo-root `MSCC.aip` and `mscc-ui/MSCC.aip` look like older leftovers (they still say R11-16-0 and R9-6-1, and they point at `C:\mscc-net9`).
- **`installers/` still holds old local `.exe` / `.deb` files** on the machines (they are gitignored). The `installers/README.md` is also a bit behind: it still talks about Avalonia in the official kits, and about some retired Ubuntu packages.
- **Factory is copied in four places.** Root `factory/` is the master. The leftover `windows-avalonia/factory/` should be removed after a check that it matches the master.
- **Shack and origin have diverged.** At this survey Shack is 4 commits ahead (Maximus note, cmd-128 brief, Windows server programs, cmd-128 report) and **1 commit behind** Ron's `R11-30-3` (21:42). That release says "Windows servers unchanged" because cmd-128 had not been pushed yet. stew-HP is 2 commits behind origin and has a clean tree. **Pull and merge (Stew, not a Build) before pushing.** Do not force-push.
