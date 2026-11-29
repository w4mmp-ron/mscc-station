# Windows Avalonia servers

This folder holds the Windows `ms-sdr-MKII`, `mscc-recv` and `Mscc-trans` binaries built for Avalonia, plus the DLLs they load (`libusb-1.0.dll`, `portaudio_x86.dll`, `pthreadVC2.dll`, `msvcr100.dll`, `vcruntime140.dll`).

`msvcr100.dll` and `vcruntime140.dll` are the app-local C runtime for pthreads and libusb. Windows loads them from this folder before it looks anywhere else.

These servers keep their ini files, calibration files and logs in `%LocalAppData%\MSCC-Avalonia\server`.

WPF must keep using `mscc-ui/Release/windows-wpf`. Do not replace the WPF binaries with these.

They are for Avalonia from cmd-118 on. Until that change lands, do not copy them into `C:\mscc-avalonia` and do not run them.
