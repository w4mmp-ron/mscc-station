# Windows — install

**This is not a Linux `.deb` kit.** Pi: [../rpi/](../rpi/). Ubuntu: [../linux/](../linux/).

## Download

The installer is **not in git**. Download it from the **Releases** page:
<https://github.com/w4mmp-ron/mscc-station/releases> (newest release at the top; older
releases stay there for roll-back).

Run the newest **`mscc-net9-R*-install.exe`** (built with Actual Installer) — currently
**`mscc-net9-R01-02-3-install.exe`** (title bar 1.2.3; the numbers are month.day.count, so 1.2.3 is newer than 12.31.1). Typical deploy folder: **`C:\mscc-net9`**.

**Before you install: .NET Desktop Runtime 9.** The client needs Microsoft's **.NET Desktop
Runtime 9** (not the plain ".NET Runtime", which cannot run it, and not the SDK). From
<https://dotnet.microsoft.com/en-us/download/dotnet/9.0>, section **.NET Desktop Runtime 9.0.x**,
install **both the x64 and the x86** Windows installers (the setup checks for the x86 one; the
client runs on the x64 one). Ignore the page's "end of support" note: MSCC is built for .NET 9.
Remote audio is part of the client.
Without it the setup asks to install it, opens that page and waits at "Click Retry to continue":
install both, then click **Retry**.

Windows SmartScreen may say "Windows protected your PC" (unknown publisher): **More info → Run
anyway**.

That installer is the **WPF** client plus the Windows servers (versions: see the Software
Versions Addendum), the PSoC radio firmware, the Black Pill firmware + flash tools, and the keyer
firmware + update tool.

**Shortcuts:** the installer puts **MSCC-NET9** (starts MSCC) and **MSCC-NET9-Release-Package**
(opens `C:\mscc-net9`) on the desktop shared by all users, and MSCC-NET9 in the Start menu.
Windows may place the desktop ones anywhere among your icons, not at the end.

**User manual:** installed with MSCC (12.30.2 or newer). Open it with the **USER MANUAL** button on the SETTINGS tab, the F1 key, or
Start menu **MSCC-NET9 → MSCC User Manual**.

**Installing over an older MSCC:** start the client once afterwards. It removes the old firmware
files left by earlier installs, so only the current ones stay in the firmware folders.

**USB driver:** a radio with Black Pill 3.17 or later needs no Zadig: Windows installs its own
driver (WinUSB) when the radio is plugged in. The PSoC firmware comes as two files of the same
version: `-WinUSB` does the same (a PC that has the Zadig driver must remove it after the firmware
update: Burning PSoC Firmware guide, "Remove the Zadig driver"); `-Zadig` keeps the Zadig driver,
for programs that need it, such as HDSDR. Older PSoC firmware, the `-Zadig` files and older Black
Pill firmware need the Zadig driver once per PC ([MSCC for Windows manual](../../docs/manuals/MSCC-WPF-Manual.pdf), Part 8, USB driver).

Factory calibration tables are installed next to the servers (`C:\mscc-net9\factory\`). The
radio keeps its own calibration (firmware with the calibration store); the client says at
connect if the radio firmware needs updating.

**Keyer (PIC on the daughter board):** close the servers, then Start menu **MSCC-NET9 →
Keyer Firmware Update** (`C:\mscc-net9\Keyer Firmware\keyer-flash-gui.exe`): Load File →
`Keyer-MCU-app-<date>.hex` → Program. Needs Black Pill 3.16 or later, or the MKII PSoC firmware in
the Addendum; settings and CQ memories are kept. **Power-cycle the radio afterwards** (no RF
until then). Command line: `keyer-flash.exe`. The `Keyer-MCU-full-` file is for the
PICkit only (bootloader + app).

**Problem reports:** post at https://multussdr.groups.io/g/main/topics with the log files. Start menu
**MSCC-NET9 → Zip MSCC log files** (`C:\mscc-net9\zip-mscc-logs.cmd`) puts them all in one zip on the
desktop and says where it is. Attach that zip.

## Use

- **Local radio on this PC:** tick **Launch Servers** and press **Connect** (or start the
  Windows servers yourself and Connect).
- **Remote to a Pi or another PC:** untick Launch Servers and Connect to that computer's IP,
  UDP port **8888** (its servers already running).
- **CW keyer:** the servers set the keyer type from the radio's firmware at start (ms-sdr 3.238):
  a Legacy radio always gets the external keyer; on a new install an MKII radio gets its built-in
  keyer once, no restart needed. The client ticks "Use external electronic keyer (legacy)" to match.
  After that your own choice is kept.

## Uninstall

Close the client and the servers, then Settings → Apps → **MSCC-NET9** → Uninstall (or run
`C:\mscc-net9\Uninstall.exe`). It removes the program files and shortcuts; your settings in
`%LOCALAPPDATA%\MSCC-NET9` stay, so a reinstall picks them up again. Since R11-12-5; older
installs have no uninstaller: install the newest release over them first. Installing a new release over an
existing one updates it in place (no uninstall needed).

How the installer is built: [`../../mscc-ui/installer/windows/README.md`](../../mscc-ui/installer/windows/README.md).
Old release notes (to R10.13.2): [`CHANGELOG.md`](CHANGELOG.md).
