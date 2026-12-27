# Windows installer

Actual Installer (10.8) project for MSCC on Windows. Replaces building from `C:\mscc-net9`.

- `MSCC.aip`: the project (the only one). Its paths are relative to this folder (SourceDir = `payload`,
  SetupFolder = `..\..\..\installers\windows`, Readme = `settings-note.rtf`), so it builds on any PC.
- `payload\`: exactly what gets installed to `<SystemDrive>\mscc-net9`.
- `stage.ps1`: copies the build outputs (servers, client, deploy scripts, factory) into `payload\`.

## Release steps
1. Build the client (`dotnet build -c Release`) and the Windows servers.
2. `pwsh installer\windows\stage.ps1`
3. Open `MSCC.aip` in Actual Installer, set AppVersion / SetupFileName, build
   (or `"C:\Program Files (x86)\Actual Installer\actinst.exe" /S MSCC.aip`, from PowerShell).
   If no .exe appears and actinst sits at 0 % CPU, it is showing a hidden "subscribe to our
   newsletter?" box (2026-11-12): answer No and the build carries on.
4. Publish (2026-11-10, Ron): installers are **not committed** (`.gitignore`). Put the new
   `.exe` and the current Pi `.deb` files on a GitHub Release, e.g.
   `gh release create R11-10-14 installers/windows/*.exe installers/rpi/*.deb --title "..." --notes-file notes.md`.
   Users download from <https://github.com/w4mmp-ron/mscc-station/releases>.

## payload sources
| Files | Source |
|---|---|
| ms-sdr-MKII, mscc-recv, Mscc-trans, portaudio_x86, pthreadVC2, libusb-1.0 (ms-sdr 3.214+, WinUSB), msvcr100 + vcruntime140 (Microsoft Visual C++ x86 runtime files the servers need, 2026-12-26) | `Release\windows-wpf\` (stage.ps1) |
| MSCC.Wpf, MSCC.Core, CommunityToolkit, NAudio, System.IO.Ports, runtimes\win | client Release build (stage.ps1; the Android / Linux / Mac folders in runtimes\ are left out) |
| Start-MsccServers.bat, runhidden.vbs | `mscc-new\deploy\` (stage.ps1) |
| zip-mscc-logs.cmd | `utility-scripts\Windows\` (stage.ps1). Start menu shortcut "Zip MSCC log files" in MSCC.aip |
| factory\ | `worktrees\factory` (stage.ps1) |
| init-files\, Install-MsccServers-AtBoot.bat | fixed, kept here (from C:\mscc-net9, 2026-11-10). mscc-init.exe and Initialize.bat removed 2026-12-26: the client does their job (Initialize.bat could wipe a working setup). MSCC-Remote and MsccRemotePhones removed 2026-12-27: Start-MsccServers.bat and the client's own remote audio do their jobs |
| PSoC Firmware\ (one folder per radio) | newest `<Radio>-<major>.<minor>-WinUSB` and `-Zadig` `.hex/.cyacd` from each `radio-psoc-firmware\<tree>\Release\` (stage.ps1; both must be there; old files in the folder are removed) |
| firmware-files.txt | written by stage.ps1: the current PSoC, Black Pill and keyer firmware files; at start the WPF client deletes any other firmware file in those folders (the installer never removes old files; `FirmwareCleanup.cs`) |
| Black Pill Firmware\ (stm32-app-flash, dfu-util, ST-Link scripts + 25 MHz bins) | `firmware-programmers\windows\stm32-flash` + `psoc-replacement-stm32\proficio-stm32f411-25MHz\release` (stage.ps1; ships only the version named in `$bpVersion`, change it after testing a new one) |
| Keyer Firmware\ (keyer-flash.exe, keyer-flash-gui.exe + newest Keyer-MCU-app / -full-<date>.hex) | `firmware-programmers\windows\keyer-flash` (built by `firmware-programmers\keyer-flash\build-exe.cmd`) + `keyer-buffer\Release` (stage.ps1). Start-menu shortcut "Keyer Firmware Update" in MSCC.aip |

(25 MHz board only; the 8 MHz build is not shipped.)
| PSoC Firmware\PSoC Programmer\ (bootloader.exe + its two DLLs, the PSoC USB updater) | fixed, kept here; moved from utilities\ 2026-12-26. The four Visual C++ setup files that were in utilities\ were removed the same day: the two DLLs the servers need are now next to them |

Seeded from `C:\mscc-net9` on 2026-11-10. Old firmware folders left out:
`Geminus MKII`, `Proficio`, `Proficio-MKII`, `Profico MKII` (duplicates of the per-radio folders).