MSCC Avalonia backend server launcher
======================================

These scripts live in the same folder as the server exes (C:\mscc-avalonia).
Launch Servers in the Avalonia window only runs while that window is open.
A radio PC that serves remote clients needs this headless start instead.

Start-MsccServers.bat
  Menu, or a silent start and stop. Commands:
    start, stop, restart, status
    legacy    sets PROFICIO-MKII=0 and restarts (legacy radio / external keyer)
    mkii      sets PROFICIO-MKII=1 and restarts (MKII internal keyer)
    keyer     shows the current PROFICIO-MKII line
  The client never writes the host mscc.ini. On Windows, legacy and mkii
  are the only way to set PROFICIO-MKII.

runhidden.vbs
  Helper used by Start-MsccServers.bat.

Install-MsccServers-AtBoot.bat
  One-click logon task so the servers start when this user signs in.
  Double-click to install. Commands: remove, status.

Settings folder
  %LocalAppData%\MSCC-Avalonia\server
  ms-sdr reads mscc.ini there when the process starts.
These scripts start and stop the three server programs in this folder.
