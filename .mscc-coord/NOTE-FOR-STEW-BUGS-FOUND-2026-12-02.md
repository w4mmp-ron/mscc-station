# For Stew: bugs found on 2026-12-02 (from Ron)

This evening Ron tested the new 32-bit Raspberry Pi package on a second Pi Zero 2 W (32-bit
Raspberry Pi OS Trixie), with the WPF client and WSJT-X on his Windows PC in Remote Digital.
FT8 now runs cleanly on it, but on the way we found four problems. The first one is already
fixed and released. For the other three we have a plan but have not changed any code yet.

**Question for you:** do you want us to make the fixes for items 2 to 4 and commit and push
them (Pi servers and WPF, our side), or would you rather we hold off? The Windows servers and
Avalonia parts are yours either way; we won't touch them.

## 1. 32-bit Trixie: recv and trans crashed at start (fixed, R12-02-0)

32-bit Raspberry Pi OS Trixie changed the size of the time values the sound system (ALSA) uses
(64-bit instead of 32-bit). The PortAudio we built on 32-bit Bookworm passed ALSA a too-small
time value, ALSA wrote past it, and both recv and trans crashed as soon as their audio started.
ms-sdr was fine.

Fix: the 32-bit package now carries two PortAudio builds, one made on Bookworm and one on Trixie,
and picks the right one when it installs. Released today in R12-02-0 (mscc 1.0.115 armhf and
the Zero version).

Your side: nothing. The Ubuntu (amd64), 64-bit Pi and Windows builds are not affected, because
their time values were already 64-bit.

## 2. The client gives up on the mic if the server's name doesn't resolve once

With the host set by name (`mscc-zero2`), the radio keyed on Tune but sent no power. The WPF log
said "Remote AF start failed: Could not resolve host 'mscc-zero2'". Windows failed to look up
the name at that one moment (it worked a minute later). Receive audio, CAT and PTT all came up,
so everything looked normal, but the remote mic never started, so the radio transmitted silence.
The only sign was one line in the client log. With the host set to the IP address it worked.

Plan (WPF): use the address the control connection already found, or retry the lookup, and show
the problem in the Remote window instead of only in the log.

Your side: please check whether Avalonia's remote mic start does the same (one lookup, fails
quietly).

## 3. The client does not show the server's power settings at connect

This is the "power settings: the server is the master" item from our note of 2026-11-20
(NOTE-FOR-STEW-POWER-SETTINGS-SERVER-IS-MASTER-2026-11-20.md), seen again. On the fresh install
the Pi's power.ini had SSB power 50, but the WPF slider showed 100 from the client's own saved
settings. The client only sends the power when the slider moves, and nothing tells the client
the server's value, so the radio ran at half power while the client showed 100. Ron had to slide
it down and back up to get full power.

Plan (Ron's design, simpler than what our earlier note suggested): ms-sdr reads power.ini itself
when a client connects and sends the SSB, CW, TUNE, AM and FM power levels to the client, the
same way it already sends the filter defaults. trans does not change. WPF already accepts SSB,
CW, TUNE and AM power from the server and moves its sliders; it only needs FM added.

Your side: the Windows ms-sdr needs the same (read power.ini at connect, send the five values),
and Avalonia needs to accept them and move its sliders.

Related, small: the Pi package starts a new install with power.ini at 50 for SSB / CW / AM, the
Windows installer at 100. With item 3 fixed the client will at least show it.

## 4. Remote Digital not restored after Disconnect / Connect (seen once)

Once, after Disconnect and Connect, WPF came back in plain Digital (server audio on the Pi's
VirtualB) instead of Remote Digital, although its settings said Remote. After a client restart
it came back in Remote Digital. Not reproduced yet.

Plan (WPF): find why the reconnect doesn't put Remote back.

Your side: if you see the same in Avalonia, let us know.
