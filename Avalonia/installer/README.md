# MSCC Avalonia installer

Actual Installer Free 10.10 project for MSCC Avalonia. The setup installs to `C:\mscc-avalonia`. WPF, `C:\mscc-net9`, and `%LocalAppData%` are not touched.

`Avalonia.aip` is at the repo root. `SourceDir`, `SetupFolder`, `IconFile` and `Readme` are absolute paths on Shack. On another PC, fix those paths before building.

## What it ships

- Self-contained `MSCC.Avalonia` from `Avalonia\publish\win-x64-sc`
- `ms-sdr-MKII`, `mscc-recv`, `Mscc-trans` and their DLLs from `mscc-ui\Release\windows-avalonia`
- The four `windows-host` scripts, `Import-FromMsccNet9.ps1` and `Add-MsccFirewall.ps1`
- `init-files`, `PSoC Firmware`, `Black Pill Firmware`, `Keyer Firmware` and `utilities` from the WPF payload `mscc-ui\installer\windows\payload` (kept there until WPF is retired)
- `factory` from the repo-root `factory` folder
- The VC++ redistributables in `utilities\` (shipped, not run), the same way WPF ships them

`power.ini` is not in the package. Uninstall removes only the files the installer put in `C:\mscc-avalonia`. `%LocalAppData%\MSCC-Avalonia` is kept. Nothing under MSCC-NET9 is removed.

## Release steps

From the repo root:

```
powershell -ExecutionPolicy Bypass -File .\Avalonia\publish-for-windows.ps1
powershell -ExecutionPolicy Bypass -File .\Avalonia\stage-avalonia-installer.ps1 -DryRun
powershell -ExecutionPolicy Bypass -File .\Avalonia\stage-avalonia-installer.ps1
```

Then build, from the repo root:

```
& 'C:\Users\n8vet\AppData\Roaming\Actual Installer\actinst.exe' /S Avalonia.aip
```

Or open `Avalonia.aip` and use Compile. Output is `installers\windows\mscc-avalonia-1.8.0-install.exe`. That exe is gitignored. A GitHub Release is a later step.

If actinst sits at 0% CPU, a hidden "subscribe to our newsletter?" box may be waiting. Answer No.

`-SyncAip` on the stage script rewrites `AppVersion` and `SetupFileName` in `Avalonia.aip` from the `<Version>` in `MSCC.Avalonia.csproj`.

## Stew in Actual Installer

1. Close MSCC. Open `Avalonia.aip` (repo root) in Actual Installer (File, Open).
2. Files: the source folder is `...\Avalonia\installer-stage` and the file list matches that folder.
3. General: App Name `MSCC Avalonia`, version 1.8.0, GUID is not the WPF one, setup file `mscc-avalonia-1.8.0-install` in `...\installers\windows`.
4. Installation: install folder `<System Drive>\mscc-avalonia`; main exe `MSCC.Avalonia.exe`.
5. Shortcuts: Desktop and Start menu "MSCC Avalonia" with the red MSCC icon; Keyer Firmware Update in the program group.
6. Uninstall: uninstaller on; Add/Remove Programs on; nothing selected under settings or registry cleanup.
7. System requirements: if there is a 64-bit only option, tick it. .NET prerequisite off.
8. Optional: one finish-page action can launch `<InstallDir>\utilities\vc_redist.x86.exe` with `/install /passive /norestart`. The default matches WPF: the files sit in `utilities\` and nothing runs. `vcredist_x86.exe` (2010) stays manual.
9. Build (Compile). If a newsletter box appears, answer No.
10. Save the project. File-count and size lines in `Avalonia.aip` may change. Tell the coordinator if anything else changed.
