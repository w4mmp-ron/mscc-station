# cmd-119b -- Avalonia installer: no scripts for users, no WPF text, folder shortcut, app-local VC runtime

> **STOP -- read first.** Build commits only. **No push, no pull, no merge, no rebase, no GitHub Release, no version bump** (Avalonia stays **1.8.0**). Follow repo-root `CLAUDE.md` and `AGENTS.md`. Allowed: `Avalonia/` (client code, scripts, `Avalonia/tools/`, `Avalonia/installer/`, `Avalonia/windows-host/`), `Avalonia.aip` at the repo root, `mscc-ui/Release/windows-avalonia/` (two new runtime DLLs only), and the repo-ignored staging folder and installer exe. **Do not edit or move** the existing `MSCC.aip` files (root, `mscc-ui/MSCC.aip`, `mscc-ui/installer/windows/MSCC.aip`), `mscc-ui/installer/` (read-only source), the root `factory/` folder (Ron's; the stage script just skips its README), `mscc-ui/Release/windows-wpf/`, the WPF client, the server sources, `installers/` tracked files, `rpi/`, `Solidus/`, `linux/`. **No edits to `Controls/UiChromeTheme.cs`.** No new protocol commands. Windows changes stay behind `OperatingSystem.IsWindows()`; Linux behavior is unchanged.
>
> **Hard limits (Shack is the radio PC).** **Never run the installer you build, `Uninstall.exe`, any server exe, `MSCC.Avalonia.exe`, `Initialize.bat` or any script that opens ports/COM/audio.** No Connect. **Never touch `C:\mscc-net9`, `mscc-ui/Release/windows-wpf`, `%LocalAppData%\MSCC-NET9`, `%LocalAppData%\MSCC`, `%LocalAppData%\MSCC-Avalonia`**; every test uses `%TEMP%\mscc-119b-test\`. The only programs you may start besides `dotnet`/`git`/PowerShell are `actinst.exe /S` (3-minute limit) and the standing deploy script. Never commit `Avalonia/installer-stage/`, publish output, bin/obj, pdb, the installer exe, or `.mscc-coord/status/*`. `git add` specific paths only.
>
> **Gate (stop and report if any fails).** (1) `git log` shows cmd-119 Build `6e0f7f0d`. (2) The working tree has Stew's uncommitted `Avalonia.aip` edit (the `dotNET`/`dotNETVersion`/`LinkDN` keys are gone, plus Actual Installer's save changes: file counts, a `[Files]` Uninstall entry, `AppVersion` with a git hash). **Keep that edit; do not `git checkout` the file.** The only other dirty file may be Stew's `.mscc-coord/NOTE-FOR-STEW-MAXIMUS-DISPLAY-2026-11-28.md`. (3) Nothing runs from `C:\mscc-avalonia`. (4) `Avalonia.aip` must not contain `dotNET=1`.

**Host:** `windows-shack` (Shack), checkout `C:\Users\n8vet\OneDrive\Documents\github\mscc-station`, PowerShell. If `git fetch` shows Shack behind origin, do not pull; commit on the current HEAD and say so.

## Why (Stew's installer test on NEW-HP, 2026-11-29, plus later direction)

1. The installer made no shortcut to the install folder (the WPF project has "MSCC-NET9-Release-Package" on the Desktop and in the program group).
2. If the VC++ runtimes are needed, the user must not hit an error: they must be handled by the installer.
3. "Why am I running scripts?" Users must not run scripts. The firewall script and the import script were both user steps.
4. **Avalonia is completely separate:** no mention of WPF or MSCC-NET9 anywhere a user can see it. **No in-app or scripted import from the old install.** A fresh install seeds the defaults and the user calibrates in Avalonia.

## Free-edition findings (Actual Installer Free 10.10; checked in the Actual Installer help, its price/edition table, its language file and the setup stub)

- **Folder shortcuts: supported.** "Create Shortcuts" is in every edition; the existing WPF `.aip` already uses a folder shortcut (target `<InstallDir>`), and Stew builds it with this Free edition.
- **Prerequisites:** the edition table lists **Standard Prerequisites = Free**, **Custom Prerequisites (the "Additional Prerequisites" list with your own conditions) = Lite and above**. Standard means one tick-box entry each for .NET, **Microsoft Visual C++ Redistributable** (one version and a "Check Libraries" DLL list, new in 10.10), Java, SQL Server Express. A standard prerequisite can **bundle a redistributable** (the link is a Setup File that goes into the setup temp folder, written `\vc_redist.x86.exe`; the setup runs it, waits, then continues) or only open a URL. The setup then needs no internet. So **Free can bundle ONE VC++ redistributable, not two**, and cannot add a custom second check.
- **Other Pro-only items that matter:** Execute Commands (so no firewall rule or script can be run by the installer), Custom Setup Icon (Lite+: the setup exe keeps the default icon in Free; the installed exe and shortcuts do have the MSCC icon), Online Installer. The .NET prerequisite is not needed (self-contained build; Stew removed it).
- **Command line:** `actinst.exe /S project.aip` is documented (exit code 0 ok, 1 error). It was used for the 12:11 build; the newsletter box can still stall it.
- **Which runtimes the installed program really needs (read from the import tables of the staged files):**
  - The three Windows servers are built with the **static** C runtime (`/MT`): no VC++ redistributable needed for them.
  - `pthreadVC2.dll` (used by all three servers) imports **`msvcr100.dll`** (VC++ 2010 x86).
  - `libusb-1.0.dll` (used by ms-sdr) imports **`vcruntime140.dll`** (VC++ 2015-2022 x86) and the Windows UCRT (part of Windows 10 and 11).
  - The 64-bit client (self-contained .NET 9, SkiaSharp, HarfBuzz, ANGLE) imports **only the Windows UCRT**: no VC++ redistributable is needed for it on Windows 10/11. The x64 redistributables in `utilities\` were never needed.

## Decisions (made here; do not reopen)

| Item | Decision |
|---|---|
| VC++ runtimes | **No installer prerequisite and no redistributable setup at all: ship the two DLLs app-local, next to the servers.** `msvcr100.dll` and `vcruntime140.dll` (both x86) go into `mscc-ui/Release/windows-avalonia/` (committed with the servers), and from there into the deploy and the installer. Windows loads a DLL from the program's own folder first, so a PC without the redistributables works, offline, with no admin prompt. Both files are Microsoft's redistributable files that may be shipped with an application. This is better than one Free-edition standard prerequisite (only one of the two fits, a failed or declined install would block the setup, it needs admin and a reboot sometimes). The `utilities\vcredist_x86.exe`, `vc_redist.x86.exe` and both x64 redistributables are **no longer staged** (about 47 MB smaller). **Fallback (only if Stew's clean-PC test fails):** tick the Free "Visual C++ Redistributable" prerequisite (2015-2022, x86) in the GUI, bundle `vc_redist.x86.exe`, keep `msvcr100.dll` app-local. |
| Sources of the two DLLs | `vcruntime140.dll`: `C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Redist\MSVC\14.44.35112\x86\Microsoft.VC143.CRT\vcruntime140.dll` (the official redist folder; take the `x86\Microsoft.VC143.CRT` one, not `onecore`; if the version folder differs, take the newest `14.*` `x86\Microsoft.VC143.CRT`). `msvcr100.dll`: extract from `mscc-ui/installer/windows/payload/utilities/vcredist_x86.exe` (VC++ 2010 SP1, 10.0.40219.325) with `C:\Users\n8vet\AppData\Roaming\Actual Installer\Data\7za.exe` into `%TEMP%\mscc-119b-test\` (the cabinet holds it as `F_CENTRAL_msvcr100_x86` or similar); if extraction does not work, copy `C:\Windows\SysWOW64\msvcr100.dll` (same file version 10.0.40219.325) and say so. Confirm both are 32-bit (PE machine 0x14C) and report version and size. |
| Launch check | On Windows, before the servers are started, `MainViewModel` checks that `msvcr100.dll` and `vcruntime140.dll` exist in the server folder (or in `Environment.GetFolderPath(SpecialFolder.SystemX86)`). If one is missing: a clear message ("A Windows component the radio servers need is missing: <file>. Reinstall MSCC Avalonia."), the servers are **not** started, Connect to a remote host still works (warning, not a lockout). |
| Server exits at once | After the servers are started, wait up to about 3 seconds; if any exits, show one message naming the program and its exit code, with the log folder `%LocalAppData%\MSCC-Avalonia\server\logs`; exit code `-1073741515` (0xC0000135) gets "a required DLL is missing". No restart loop. Put it where `MainViewModel` (line ~1987) already awaits `_radio.StartAsync(launchSubsystems...)` (read `UdpRadioService.LaunchSubsystems`, line ~1535, for the process handles; a small getter or event on the service is fine). Windows only. |
| Folder shortcut | Restore the WPF-style folder shortcuts, named **MSCC Avalonia Folder**: Desktop and program group, target `<InstallDir>`, working dir `<InstallDir>`. |
| Scripts | **Users run no script.** Remove `Import-FromMsccNet9.ps1` and `Add-MsccFirewall.ps1` from the installer payload and from `C:\mscc-avalonia` (the deploy script deletes them if present). Move both with `git mv` into `Avalonia/tools/` (developer-only, never shipped). The Windows firewall asks once on the first Connect (servers listen on UDP); that is the only step. The headless-host scripts (`Start-MsccServers.bat`, `Install-MsccServers-AtBoot.bat`, `runhidden.vbs`, README) stay beside the servers as optional tools for a PC that serves remote clients; nothing in the normal install tells the user to run them. |
| Import | **Dropped.** No dialog, no detection of any other install, no copy. A fresh install seeds the defaults from `<exe>\init-files` (cmd-116/118 behavior, unchanged). The user calibrates in Avalonia. |
| WPF text | No user-visible text mentions WPF, MSCC-NET9 or the old install. User-visible means: anything installed (files, README, rtf), the installer pages, the app UI and its tooltips. Developer docs under `Avalonia/installer/README.md` and the briefs may name source paths. |
| Seeder | Unchanged except as noted in section 3 (nothing about importing). |
| power.ini | Fix the stage rule: the forbidden names `power.ini` and `power_cal-restore-NEW-HP.ini` apply to the **stage root only**. `init-files\power.ini` (a real default) is staged again (23 files in `init-files`). |

## Do this

### 1. Runtime DLLs (committed with the servers)

Obtain `vcruntime140.dll` and `msvcr100.dll` as in Decisions; copy them into `mscc-ui/Release/windows-avalonia/` (do not touch `windows-wpf`). Update that folder's `README.md` (two sentences: they are the app-local C runtime for libusb and pthreads). Update `deploy-to-working-folder.ps1` and `stage-avalonia-installer.ps1` so the server file list includes the two DLLs (8 files), with the same missing-file guard. The existing byte check ("contains `MSCC-Avalonia/server`, no `MSCC-NET9`") applies to the three exes only.

### 2. Scripts out of the product

- `git mv Avalonia/Import-FromMsccNet9.ps1 Avalonia/tools/Import-FromMsccNet9.ps1` and `git mv Avalonia/Add-MsccFirewall.ps1 Avalonia/tools/Add-MsccFirewall.ps1`. Fix any path inside them that assumed their old folder (`$PSScriptRoot\init-files` in the import script now points to `..\installer-stage\init-files` or the repo payload; keep it working for developers, or note the limit in a header comment).
- `deploy-to-working-folder.ps1`: stop copying both scripts into `C:\mscc-avalonia`; add both names to the cleanup list (delete if present, logged, idempotent); drop the "script is missing" refusals; keep `Start-MsccServers*`/`Install-...-AtBoot.bat`/`runhidden.vbs`/README copy.
- `stage-avalonia-installer.ps1`: remove both from the plan and from the "plan is missing" audit; add them to the forbidden-name list (stage root and anywhere); skip `utilities\vcredist_x86.exe`, `vcredist_x64.exe`, `vc_redist.x86.exe`, `vc_redist.x64.exe` (the rest of `utilities\` stays: `bootloader.exe`, `Bootloader_Utils.dll`, `CyUSB.dll`); skip `README.md` when copying `factory\` (it names the old folders); apply the power.ini fix; add `msvcr100.dll` and `vcruntime140.dll` to the "plan must contain" audit; add an audit that fails on any staged `*.ps1` (the stage must have no PowerShell scripts at all) and warns on user-visible text matching `WPF|MSCC-NET9|mscc-net9|MSCC\.Wpf|MSCC-Remote` in the staged `*.txt/*.md/*.rtf/*.bat/*.vbs/*.ini` files. Expect the stage to be about 130 MB.

### 3. App changes (Windows only, `Avalonia/src/`)

- The launch check and the exit-at-once message from Decisions. Wording plain, no file paths except the logs folder. Unit-style test with a temp folder if the check is a pure function (`WindowsRuntimeCheck.Missing(serverFolder, systemX86)`), never by starting a server.
- `Views/MainWindow.axaml:1888` tooltip: remove "(same as WPF AGC button)".
- `Start-MsccServers-README.txt` (in `Avalonia/windows-host/`): remove "No MSCC-Remote. No WPF. This folder is Avalonia only." and any other WPF text; say only what the scripts do.
- Reword the two stale dev-doc lines `KEYER-MEMORY-GUI-GUIDE.md:251` and `TESTING.md:42` so they no longer name `MSCC-NET9` / `C:\mscc-net9` (use `%LocalAppData%\MSCC-Avalonia\server` and `C:\mscc-avalonia`).
- Run `rg -i "WPF|MSCC-NET9|mscc-net9" Avalonia/src` and reword every **user-visible string** (UI text, tooltips, dialogs, log lines shown to the user) that still names them; comments may stay. Report each change.

### 4. `Avalonia.aip` (start from Stew's working-tree file)

- Keep the working file as the base (no `dotNET*` keys; no `dotNET=1`). Add two shortcuts to `[Shortcuts]` in the WPF form: `<Desktop>*?MSCC Avalonia Folder*?<InstallDir>*?*?*?<InstallDir>*?*?0*?Normal*?No` and `<ProgramGroup>*?MSCC Avalonia Folder*?<InstallDir>*?*?*?<InstallDir>*?*?0*?Normal*?No`. Keep the Desktop and Programs "MSCC Avalonia" shortcuts and Keyer Firmware Update. Renumber so the keys are `0..n` with no gaps.
- Set `AppVersion=1.8.0` (remove the appended git hash if Actual Installer wrote one; it may add it again on a build, which is harmless). Keep UTF-8 with BOM and CRLF.
- No prerequisite key of any kind (the app-local runtime replaces it). `Readme=` stays (`settings-note.rtf`).
- `Avalonia/installer/settings-note.rtf`: **replace** with exactly: "Your settings are kept." / "Installing, updating or uninstalling MSCC Avalonia does not touch your settings. They are stored in %LOCALAPPDATA%\MSCC-Avalonia." (nothing about importing or any other install).
- `Avalonia/installer/README.md` (developer doc): remove the "Stew in Actual Installer" step that mentions the .NET prerequisite and the optional VC++ finish action; say the VC++ DLLs are app-local; say the two scripts live in `Avalonia/tools/`; keep source paths factual. Fix the sentence "`power.ini` is not in the package" (only the loose root file is excluded).

### 5. Verify (no program of ours is run)

- `dotnet build Avalonia/MSCC.Avalonia.sln -c Release`: 0 errors; Linux-path build `-p:MsccWindowsAudio=false`: 0 errors.
- Both DLLs: x86, versions, sizes, hashes reported; `windows-wpf` unchanged.
- Stage `-DryRun`, then the real stage. Report: file count and MB; no `*.ps1`; no redistributable setup exe; the two DLLs sit beside the three server exes; `init-files` has 23 files; `factory` has no README; no forbidden name; the audit output.
- Import-table check on the staged files (same method as the review): `ms-sdr-MKII.exe` needs libusb and pthreadVC2, recv/trans need portaudio_x86 and pthreadVC2, every non-system DLL those import is present in the stage root, and `msvcr100.dll` and `vcruntime140.dll` are present.
- `Avalonia.aip`: `Compare-Object` against the HEAD copy (paste the changed lines), no `dotNET=1`, GUID unchanged, new shortcut keys present, the three existing `.aip` files unchanged in `git status`.
- Text audit: `rg -i "WPF|MSCC-NET9|mscc-net9"` over the staged text files (expect none) and over `Avalonia/installer/settings-note.rtf`.

### 6. Commit, then the standing end step and the rebuild

Commit only, no push. `git add` specific paths: the moved scripts (both old and new paths), `Avalonia/deploy-to-working-folder.ps1`, `Avalonia/stage-avalonia-installer.ps1`, `Avalonia/installer/`, `Avalonia/windows-host/`, `Avalonia.aip`, `mscc-ui/Release/windows-avalonia/` (the two DLLs and README), the changed `Avalonia/src/` files, the two dev docs. Message: `Avalonia installer: no user scripts, app-local VC runtime, folder shortcut, no WPF text; scripts moved to Avalonia/tools`. Then, from `Avalonia\` (only if nothing runs from `C:\mscc-avalonia`):

```
powershell -ExecutionPolicy Bypass -File .\publish-for-windows.ps1
powershell -ExecutionPolicy Bypass -File .\deploy-to-working-folder.ps1
powershell -ExecutionPolicy Bypass -File .\stage-avalonia-installer.ps1
```

Then from the repo root rebuild the installer with the same limited command as cmd-119:

```
$ai = 'C:\Users\n8vet\AppData\Roaming\Actual Installer\actinst.exe'
$p  = Start-Process $ai -ArgumentList '/S','Avalonia.aip' -PassThru
if (-not $p.WaitForExit(180000)) { Stop-Process -Id $p.Id -Force }
```

Report the new `installers\windows\mscc-avalonia-1.8.0-install.exe` (size, timestamp, hash; it must be newer than the stage) or "stalled" (then Stew builds it in the GUI). **Never run it.** Check `git status`: the exe and the stage folder are ignored; if actinst rewrote `Avalonia.aip`, show the diff and keep it only if it is counts, the `AppVersion` hash or the `[Files]` Uninstall entry (commit that as a second small commit, never `dotNET`). Confirm the deploy: `C:\mscc-avalonia` has no `Import-FromMsccNet9.ps1` and no `Add-MsccFirewall.ps1`, and has `msvcr100.dll` and `vcruntime140.dll` next to the servers.

## Report back to Stew

Commit hash; the gate results; the two DLLs (source, version, size, x86); the `Avalonia.aip` line diff; the stage dry-run and summary (files, MB, audit); the import-table check; the text-audit results and every user-visible string you changed; whether `actinst /S` produced the exe (path, size, timestamp, hash) or stalled; the deploy summary; confirmation that no installer, server or Avalonia exe was run and `C:\mscc-net9` and every `%LocalAppData%` folder were untouched.

## Stew in Actual Installer (GUI steps; only if the CLI stalled)

1. Close MSCC. Open `Avalonia.aip` (repo root). Check Shortcuts: Desktop "MSCC Avalonia", Desktop "MSCC Avalonia Folder", program group "MSCC Avalonia Folder", Programs "MSCC Avalonia", program group "Keyer Firmware Update".
2. Prerequisites page: **nothing ticked** (no .NET, no Visual C++). Only if the clean-PC test below fails: tick "Visual C++ Redistributable", choose 2015-2022 x86, add `vc_redist.x86.exe` from the VC++ folder as the link file; tell the coordinator.
3. Files page: the source is `...\Avalonia\installer-stage`; no `.ps1` files in it. Compile. If a "newsletter" box appears, answer No. Save.

## Stew's check (printable; on a PC that does not have the VC++ runtimes if you can, otherwise NEW-HP)

- [ ] Run `mscc-avalonia-1.8.0-install.exe`. Pages say **MSCC Avalonia**; no prerequisite popup; no mention of WPF anywhere.
- [ ] After install the Desktop has **MSCC Avalonia** and **MSCC Avalonia Folder**; the folder shortcut opens `C:\mscc-avalonia`. The Start menu has both too.
- [ ] `C:\mscc-avalonia` contains no `.ps1` files. `msvcr100.dll` and `vcruntime140.dll` sit beside `ms-sdr-MKII.exe`.
- [ ] Launch from the Desktop icon: settings folder `%LocalAppData%\MSCC-Avalonia\server` appears with the default inis and `logs\`; no warning.
- [ ] Settings: pick audio and COM port. Launch Servers on, Connect: the Windows firewall asks once, allow it (Private). No "Log file open failed", no missing-DLL message; the three servers run from `C:\mscc-avalonia`.
- [ ] Calibrate in Avalonia. Local RX, TX into the dummy load.
- [ ] Close MSCC, uninstall (Settings, Apps): program files and shortcuts go; `%LocalAppData%\MSCC-Avalonia` stays.
- [ ] If any server dies at start, the app shows a clear message with the program name and exit code (send it to Stew).