# MSCC for Windows — Change Log (draft)

Installer: `mscc-net9-R<version>-install.exe` (WPF client + Windows servers). Install the newest one; older installers in this folder are kept for roll-back only.

## R01-02-3 — 2027-01-02  (Windows ms-sdr 4.3; WPF 1.2.3 = 1.2.2 with a new number; recv 3.175, trans 3.188, Pi mscc 1.0.138, all PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

- **Smaller log on Windows:** ms-sdr no longer writes a line for every ALC meter reading (about 16 a second in transmit), so the log files are easier to read. The ALC meter works as before. Tested on a Proficio MKII.

## R01-02-2 — 2027-01-02  (WPF 1.2.2; Windows servers, Pi mscc 1.0.138, all PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

### Fixed
- **MSCC could freeze** when Connect and Disconnect were pressed quickly while it was still connecting, for example during a keyer change, and had to be closed with Task Manager. Now it makes one connection at a time, and a Disconnect ends a connection that is still starting.

### External keyer box (CW tab)
- **A clear question before the change:** "Switch to an external keyer?" or "Switch to the radio's built-in keyer?". OK: MSCC saves the change and reconnects by itself. Cancel: nothing changes.
- Connect / Disconnect is gray until the change is finished.

### Tested
- On a Proficio MKII with the servers on the Windows PC: both keyer questions, Cancel, and quick Connect / Disconnect.
- **PSoC firmware Proficio MKII PTT 3.200** (unchanged), same radio: update over USB, receive, TUN, PTT, foot switch, CW with the paddle, PTT in CW and CQ memory. The transmit frequency was not measured.

## R01-02-0 — 2027-01-02  (WPF 1.2.0; Windows servers, Pi mscc 1.0.138, all PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

### Volume and Mic Gain
- **Click the number to mute:** click the number beside Volume or Mic Gain, in Phones and Digital, and it changes to MUTE. Click again, or move the slider, to unmute. The right-click on the sliders no longer mutes.

### Tested
- All four mutes, on a Windows PC.

## R01-01-3 — 2027-01-01  (WPF 1.1.3; Windows servers, Pi mscc 1.0.138, all PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

Client numbers are month.day.count, so 1.1.3 (January 1, 2027) is newer than 12.31.1.

### Remote Audio window
- **New look:** buttons with a light bar like the main window, dark lists, and separate RECEIVE and TRANSMIT boxes. The former tick boxes are now buttons; a lit bar means on.
- **RADE status panel:** SYNC, NO SYNC, TRANSMIT or END OF OVER in large letters, with the SNR, the last station heard and the MIC bar.
- **PTT button** at the top right, in RADE. It does the same as PTT on the main window.
- **Two EQ reset buttons:** Reset RX EQ and Reset TX EQ. Before, there was no reset for the transmit EQ.
- **OPEN FOLDER buttons** under RECEIVE and TRANSMIT open the folder with the RADE recordings. Clicking the "Saved" line or the MIC line no longer does.
- **The window follows the colors of the main window** (BACKGROUND, PANEL, ACCENT) and the skins, also while it is open.
- The window is at least 500 wide, so the buttons always fit.

### Tested
- On a radio with the servers on the Windows PC, RADE V2: PTT in both windows, a voice over, both OPEN FOLDER buttons, and the color change.
- **Not yet tested:** the new window with the radio on another computer (Phones, Digital and RADE).

### Installer
- The installer and the Windows list of installed apps show the version with the year in front, **27.1.1.3**. Without it, the installer asked "Do you really want to install an older version (1.1.3)?". MSCC itself shows 1.1.3.

### Outstanding issues
- The same as in R12-30-0, below.

## R12-31-1 — 2026-12-31  (WPF 12.31.1; Windows ms-sdr 4.1, recv 3.175, trans 3.188; Pi mscc 1.0.138 with ms-sdr 4.1, recv 3.173, trans 3.178; all PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

### RADE voice: recordings
- **Record what you receive:** a new **Record** box beside Mute phones saves each RADE over as two files, the decoded voice and the RADE signal itself. The newest 20 overs are kept, up to 5 minutes each. Off at first. The line under the boxes shows what is being saved; click it to open the folder.
- **Record what you send** can now be turned off: **Record** box beside AGC. On at first, newest 10 kept, as before.
- Mute phones, Record and Playback EQ are on one line.
- The user manual describes both boxes.

### TUN in CW
- **No noise burst when TUN goes on or off in CW** (Windows and Raspberry Pi). With MONITOR off, receive is silent from the moment TUN is switched on until just after it is off.
- **Windows: TUN no longer waits for a WiFi SWR meter that stopped answering.** It gives up after 0.3 seconds per step, as on the Raspberry Pi.

### Remote Phones
- **Windows servers: Remote Phones is about 8 dB lower**, the same level as from a Raspberry Pi. If it is now too soft, raise Play volume in the Remote window.

### Tested
- Recording of received overs on 20 m in V2, with several stations. All automated client and server tests pass.
- TUN in CW on Windows with a radio (ms-sdr 4.0, recv 3.174): no noise burst.
- **Not yet tested on the air:** the Record box for what you send, and recording received V1; the TUN change on a Raspberry Pi; the new Remote Phones level and the SWR meter time limit (Windows ms-sdr 4.1, recv 3.175).

### Outstanding issues
- The same as in R12-30-0, below.

## R12-30-3 — 2026-12-30  (WPF 12.30.3; Windows servers, Pi mscc 1.0.137, all PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

### Clocks above the spectrum
- The date on the LOCAL, UTC and WWV clocks is now month/day/year (12/30/26), whatever region Windows is set to.

### Tested
- All automated client and server tests pass. The new dates have not been checked on the screen.
- **Not yet tested with a radio:** the servers of R12-30-0 on any Raspberry Pi.

### Outstanding issues
- The same as in R12-30-0, below.

## R12-30-2 — 2026-12-30  (WPF 12.30.2; Windows servers, Pi mscc 1.0.137, all PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

### User manual
- **The user manual comes with MSCC:** the installer puts it on the PC. Open it with the new **USER MANUAL** button at the top of the SETTINGS tab, with the F1 key, or from the Start menu (MSCC-NET9, MSCC User Manual). If the file is missing, the manual on the internet opens.

### Zip MSCC log files
- **Private details are replaced in the zip:** Windows user name, computer names, network addresses, e-mail addresses, your own callsign and grid (as set in the FreeDV Reporter window) and the CQ memory texts. The log files on the PC are not changed.

### Tested
- Windows: USER MANUAL button, F1, Start menu entry, a missing manual file, install over the old version, uninstall, new install.
- WWV clock (R12-30-0) on 15 MHz for more than an hour, with a real loss of sound: it started over and no wrong date was shown.
- **Not yet tested with a radio:** the servers of R12-30-0 on any Raspberry Pi.
- All automated client and server tests pass.

### Outstanding issues
- The same as in R12-30-0, below.

## R12-30-0 — 2026-12-30  (WPF 12.30.0; Windows ms-sdr 3.255, recv 3.172, trans 3.188; Pi mscc 1.0.137 with ms-sdr 4.0, recv 3.171, trans 3.178; all PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

### WWV clock
- **Fixed: a wrong date.** When a short piece of radio sound was lost, the clock could show a wrong date (seen once: the year 2077). The receive server now starts over when sound is lost, and uses a time that doesn't fit the running clock only when the next reading agrees.

### Log files
- The client log uses plain characters only. Long dashes and arrows showed as garbage in some programs.

### Manuals
- **One manual for Windows:** the MSCC for Windows manual has a new Part 8, Setup and help: installing, USB driver, first start, WSJT-X, troubleshooting and where MSCC keeps its files. It replaces the Operator's Guide: Windows.
- FREQ CAL: every message in RESULT is explained.

### Tested
- Windows, with a Proficio Legacy on WWV 15 MHz: the clock shows the right time, within 0.1 s of the PC clock, and the log has no odd characters.
- FREQ CAL AUTO on WWV 20 MHz with R12-29-9 on Windows.
- **Not yet tested with a radio:** the new start over after lost sound (tested with recorded signals only), and the servers on any Raspberry Pi.
- All automated client and server tests pass, and every file in the installers was checked.

### Outstanding issues
- **Pi Zero 2 W with a PSoC radio:** `CW_CARRIER=2` no longer has any effect there. The Zero's USB can't carry the receive and transmit streams at once, so receive or transmit may break up. Not tested; use a Pi 4 or 5 with these radios. A Zero with a Black Pill is not affected.
- Black Pill 3.31: RIT also moves the transmit frequency, and split is ignored.
- Windows: after the radio's USB was unplugged or the radio was switched off and on, the spectrum and audio may stay off until you Disconnect and Connect. The new servers try to start them again by themselves; not tried yet.
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.

## R12-29-9 — 2026-12-29  (WPF 12.29.9; Windows ms-sdr 3.255, recv 3.171, trans 3.188; Pi mscc 1.0.136 with ms-sdr 4.0, recv 3.170, trans 3.178; all PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

### Frequency calibration (FREQ CAL tab)
- **Much faster: AUTO and CHECK take about 5 seconds instead of 70**, and measure to a small fraction of a Hz.
- **AUTO asks first.** It shows how far off the radio is and the new correction, and stores it only when you click Yes. If the radio is right already, it says ALREADY CORRECT.
- A weak or unsteady signal is refused: MSCC says so and stores nothing. LOOSE is gone, you no longer choose.
- **Any steady carrier can be the reference** if you know its exact frequency, not only WWV: useful for radios with only 2200 and 630 m.
- MANUAL: 0.05 ppm per click, 1 ppm with Ctrl + click. The correction in use is shown in ppm.
- Fixed: the radio could keep its old correction. The servers now read it back and send it again if needed.
- Fixed: in CW the radio could stay 100 Hz off after a new correction, until the frequency was changed.
- New layout: buttons in the middle, progress bar beside them, RESULT on two lines.
- **Update the client and the servers together.** With older servers AUTO and CHECK still take about 70 seconds.
- The radio itself corrects in whole Hz, so CHECK can still show up to about 1 Hz.

### Version number
- Pi ms-sdr goes from 3.248 to 4.0. The number after the point can't be higher than 255, so 4.0 follows 3.255.

### Tested
- With a Proficio Legacy and the servers on Windows, on WWV 5 MHz: AUTO, CHECK and MANUAL. After a correction, CHECK showed less than 1 Hz.
- **Not yet tested with a radio: the new servers on any Raspberry Pi**, other radios than the Proficio Legacy, FREQ CAL with a weak signal, RESET, and the new client with older servers.
- Transmit was not tested again; the transmit server is unchanged.
- All automated client and server tests pass, and every file in the installers was checked.

### Outstanding issues
- **Pi Zero 2 W with a PSoC radio:** `CW_CARRIER=2` no longer has any effect there. The Zero's USB can't carry the receive and transmit streams at once, so receive or transmit may break up. Not tested; use a Pi 4 or 5 with these radios. A Zero with a Black Pill is not affected.
- Black Pill 3.31: RIT also moves the transmit frequency, and split is ignored.
- Windows: after the radio's USB was unplugged or the radio was switched off and on, the spectrum and audio may stay off until you Disconnect and Connect. The new servers try to start them again by themselves; not tried yet.
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.

## R12-29-3 — 2026-12-29  (WPF 12.29.3; Windows ms-sdr 3.252, recv 3.170, trans 3.188; Pi mscc 1.0.135 with ms-sdr 3.248, recv 3.169, trans 3.178; all PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

### WWV clock
- **New: a WWV clock next to LOCAL and UTC**, above the spectrum on the MAIN tab (TIME DISPLAY in the S/W window). It shows the time received over the air from WWV, not the computer's clock.
- It needs AM on 2.5, 5, 10, 15, 20 or 25 MHz (within 100 Hz). Otherwise it shows WWV AM REQUIRED.
- It shows SEARCHING... first; the time usually comes after 3 to 5 minutes, later when the signal is weak or fading. If the signal fades after that, the clock runs on for up to 10 minutes.
- The computer's clock is never changed.
- **Update the servers too** (this PC or the Pi). With older servers the clock always shows WWV AM REQUIRED.

### Clock row
- UTC now sits over the center line of the spectrum, with LOCAL to its left and WWV to its right.
- LOCAL and UTC change right on the second. They could be up to a second late.

### Logs
- Server logs: some characters (long dash, arrow) showed as garbage in log viewers. They are plain characters now.

### Tested
- With a Proficio Legacy: the WWV clock on 10 MHz with the servers on a Pi 5. With the servers on Windows, the WWV time was tested on 5 MHz in the logs only, not yet on the screen.
- Not tried: the new servers on a Pi Zero 2 W and on 32-bit Raspberry Pi OS. Transmit was not tested again; in trans only log texts changed.
- All automated client and server tests pass, and every file in the installers was checked.

### Outstanding issues
- **Pi Zero 2 W with a PSoC radio:** `CW_CARRIER=2` no longer has any effect there. The Zero's USB can't carry the receive and transmit streams at once, so receive or transmit may break up. Not tested; use a Pi 4 or 5 with these radios. A Zero with a Black Pill is not affected.
- Black Pill 3.31: RIT also moves the transmit frequency, and split is ignored.
- Windows: after the radio's USB was unplugged or the radio was switched off and on, the spectrum and audio may stay off until you Disconnect and Connect. The new servers try to start them again by themselves; not tried yet.
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.

## R12-27-9 — 2026-12-27  (WPF 12.27.9; Windows recv 3.166 and trans 3.187; Pi mscc 1.0.134 with recv 3.165 and trans 3.177; Windows ms-sdr 3.249, Pi ms-sdr 3.245, all PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

### Sound devices (servers on the Windows PC)
- **An unplugged headset no longer stops the station.** The spectrum keeps running, and TUN still works. When the headset is plugged in again, its sound and mic come back by themselves. Before, there was no transmit until Disconnect and Connect. RADE transmits again after the headset is back.
- **Phones and Digital stay on the device you chose.** When Windows renumbered its sound devices, the sound could come out of another one.
- If the Digital mic disappears while MSCC runs, digital modes send nothing until it is back. They no longer use the Phones mic instead.
- SETTINGS → Audio lists an unplugged device as "(not connected)" and keeps it. Choosing another device used to erase it.

### Remote audio and RADE
- The extra delay after a network stall is removed after a few seconds. It used to stay until the audio was restarted.
- The Setup box in the Remote window shows only a setup that fits the running mode.
- Equalizer settings are read correctly on PCs that use a decimal comma.

### Transmit
- **TUN goes off before a change of band or VFO.** Before, the new band or VFO could get the wrong mode, and TUNE could be saved as a band's mode.
- **Calibration tabs:** PTT and TUN go off before a tab opens. QRP CAL opened with TUN on used to raise the carrier to 100%. Going straight from TX IQ to QRP CAL no longer leaves the radio on the wrong band.
- Disconnecting on the TX IQ tab turns the carrier off and restores frequency, mode and power.
- **SWR fault:** PTT, TUN, 2 TONE and the calibration carriers all go off and stay off until you reset the fault.
- Remote CAT: the radio goes back to receive when the CAT program closes or crashes while transmitting.

### Spectrum and settings
- Switching between VFO A and B many times no longer slows down tuning. Tuning no longer adds extra lines to the waterfall.
- Leaving DIG-U with a band button puts the audio back to what you had before.
- Settings are saved safely: a file in use by another program no longer closes MSCC.
- **Reset configuration to defaults** now really resets, and keeps your favorites, band stacks, skins, remote audio setups and calibration.

### Raspberry Pi (mscc 1.0.134)
- The Pi servers already kept running when a headset was unplugged. New: if the sound cards changed while you were using another device, Phones and Digital still open the device you chose, never another card.
- recv 3.165 and trans 3.177. Tested with simulated sound cards only, **not yet with a radio**.

### Tested
- On Windows with a radio: headset unplugged and plugged in again, RADE, TUN, 2 TONE, QRP CAL, bands and VFOs.
- Not tried: a real SWR fault, remote audio from another computer, the Digital device unplugged, Reset configuration.

### Outstanding issues
- **Pi Zero 2 W with a PSoC radio:** `CW_CARRIER=2` no longer has any effect there. The Zero's USB can't carry the receive and transmit streams at once, so receive or transmit may break up. Not tested; use a Pi 4 or 5 with these radios. A Zero with a Black Pill is not affected.
- Black Pill 3.31: RIT also moves the transmit frequency, and split is ignored.
- Windows: after the radio's USB was unplugged or the radio was switched off and on, the spectrum and audio may stay off until you Disconnect and Connect. The new servers try to start them again by themselves; not tried yet.
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.

## R12-27-0 — 2026-12-27  (WPF 12.27.0, same as 12.26.5 except the number; Windows ms-sdr 3.249, recv 3.165 and trans 3.186, Pi mscc 1.0.133, all PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

### New
- **Zip MSCC log files:** puts all the log files in one zip on your desktop, to send with a problem report, and says where the zip is. Start menu **MSCC-NET9 → Zip MSCC log files**, or double-click `C:\mscc-net9\zip-mscc-logs.cmd`. It works with MSCC open or closed.

### Removed from the installer
- **`MSCC-Remote.exe`** (a small window to start and stop the servers): use `Start-MsccServers.bat`, which does the same.
- **`MsccRemotePhones.exe`** (the old separate remote audio program): remote audio is part of MSCC.
- If MSCC is already installed, the old files stay in `C:\mscc-net9`. They do no harm and can be deleted.

### Manuals
- The WPF manual and the Windows install guide explain Zip MSCC log files.

### Outstanding issues
- **Pi Zero 2 W with a PSoC radio:** `CW_CARRIER=2` no longer has any effect there. The Zero's USB can't carry the receive and transmit streams at once, so receive or transmit may break up. Not tested; use a Pi 4 or 5 with these radios. A Zero with a Black Pill is not affected.
- Black Pill 3.31: RIT also moves the transmit frequency, and split is ignored.
- Windows: after the radio's USB was unplugged or the radio was switched off and on, the spectrum and audio stay off until you Disconnect and Connect.
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.

## R12-26-5 — 2026-12-26  (WPF 12.26.5; Windows ms-sdr 3.249, recv 3.165 and trans 3.186 unchanged; Pi mscc 1.0.133 with ms-sdr 3.245, recv 3.164 and trans 3.176 unchanged; PSoC firmware 1.200, 2.1, 3.200, 4.200, 5.1, 6.200, 7.200, 8.200; Black Pill 3.31 and keyer 20261216 unchanged)

### Important: the PSoC firmware in earlier releases
- **The stored CW carrier was still in the PSoC firmware of every release from R12-11-0 to R12-26-2.** In R12-17-3 we said it was removed, but only the setting in MSCC was gone. The code stayed in the radio firmware. That was our mistake.
- **What it could do:** with it switched on, a comb of signals in receive, and a radio that stopped answering on USB until it was turned off.
- **Who could be hit:** a Raspberry Pi with `CW_CARRIER=1` or `CW_CARRIER=2` in `mscc.ini`. On Windows, MSCC has kept it switched off since R12-17-3.
- **Now it really is gone** from the firmware of all 8 PSoC radios. The servers also refuse to use it with any PSoC radio, whatever `mscc.ini` says. The Black Pill still has it.

### Radio firmware: please update every PSoC radio
- **The version numbers started again. 1.200 is NEWER than 1.249.** Use the file for your radio from this release, even though its number is lower.

| Radio | New | Replaces |
|---|---|---|
| Proficio Legacy | **1.200** | 1.249 and all before it |
| Ultimus Legacy | **6.200** | 6.249 |
| Proficio MKII PTT | **3.200** | 3.253 |
| Ultimus MKII PTT | **8.200** | 8.253 |
| Proficio MKII ATU | **4.200** | 4.254 |
| Ultimus MKII ATU | **7.200** | 7.254 |
| Geminus Legacy | **5.1** | 5.161 |
| Geminus MKII | **2.1** | 2.163 |

- Install this MSCC release first, then update the radio. The calibration in the radio is kept.
- Black Pill 3.31 has not changed. Its numbers go on as before.

### New
- **The amplifier calibration (AMP CAL) is stored in every PSoC radio**, not only in the Legacy ones. The first time MSCC starts with the new firmware, the values on your computer are copied into the radio.

### Fixed
- **After TUN, your receive filter stays as you set it.** Before, the radio went to 100-5500 Hz while MSCC showed your own filter.
- **After connecting, the Phones / Digital button agrees with where the sound goes.** Before, MSCC could show Phones while the sound went to Digital.

### Tested
- Raspberry Pi 5 and Windows, each with a Proficio Legacy 1.200: all calibration values kept, both VFOs, TUN, and CW with the key, without a fault. On Windows this was the released installer.
- All automated client and server tests pass, and every file in the new packages was checked against the last release.
- **Not yet tested on a radio:** the firmware for the other seven PSoC radios. It builds cleanly, and has the same changes as Legacy.
- **Also not yet tested:** AMP CAL RESET ALL on a radio, a first install on a Pi, a keyer update over WinUSB, and remote audio with the radio on another computer on .NET 9.

### Outstanding issues
- **Pi Zero 2 W with a PSoC radio:** `CW_CARRIER=2` no longer has any effect there. The Zero's USB can't carry the receive and transmit streams at once, so receive or transmit may break up. Not tested; use a Pi 4 or 5 with these radios. A Zero with a Black Pill is not affected.
- Black Pill 3.31: RIT also moves the transmit frequency, and split is ignored.
- Windows: after the radio's USB was unplugged or the radio was switched off and on, the spectrum and audio stay off until you Disconnect and Connect.
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.

## R12-26-2 — 2026-12-26  (WPF 12.26.2; Windows ms-sdr 3.247, recv 3.165 and trans 3.186 unchanged; Pi mscc 1.0.132 with ms-sdr 3.243, recv 3.164 and trans 3.176 unchanged; Proficio Legacy 1.249, Ultimus Legacy 6.249; other PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

### New
- **Proficio Legacy and Ultimus Legacy: the amplifier calibration (AMP CAL) is stored in the radio**, like QRP CAL. It goes with the radio to another computer. This needs radio firmware 1.249 (Ultimus 6.249) **and** this release's servers.
- **You don't have to calibrate again.** The first time MSCC starts with the new firmware, the values on your computer are copied into the radio. After that the radio's values are used.

### Fixed
- **Manual, AMP CAL:** it now says where the values are kept, and that a band that isn't calibrated gives almost no power with AMP on. It used to say RESET ALL gives full drive; that was wrong.
- **Tips** on Save settings and on the AMP CAL RESET ALL button say the same.

### Radio firmware
- **Proficio Legacy and Ultimus Legacy:** update to 1.249 / 6.249 if you use an amplifier. Without the update MSCC works as before, and AMP CAL stays on the computer.
- **Other radios:** no update needed if you have R12-20-1's.

### Tested
- Windows with a Proficio Legacy 1.249: the values stayed in the radio with its power off, the radio's value was used instead of a different one on the computer, 30 m gave full power with AMP on, and all 10 bands kept their values after MSCC was stopped and started.
- Raspberry Pi 5 with the previous package (1.0.131): receive and TUN work.
- All automated client and server tests pass, and every file in the new packages was checked against the last release.
- **Not yet tested:** the new server on a Pi, Ultimus Legacy 6.249, AMP CAL RESET ALL on a radio, a first install on a Pi, a keyer update over WinUSB, and remote audio with the radio on another computer on .NET 9.

### Outstanding issues
- **New to this list:** after TUN the receive filter stays at 100-5500 Hz while MSCC shows your own filter.
- **New to this list:** after connecting, MSCC can show Phones while the sound goes to Digital.
- Black Pill 3.31: RIT also moves the transmit frequency, and split is ignored.
- Windows: after the radio's USB was unplugged or the radio was switched off and on, the spectrum and audio stay off until you Disconnect and Connect.
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.

## R12-26-1 — 2026-12-26  (WPF 12.26.1; Windows ms-sdr 3.246, recv 3.165, trans 3.186 unchanged; Pi mscc 1.0.131 with the same servers ms-sdr 3.242, recv 3.164, trans 3.176; PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

No radio firmware update needed if you have R12-20-1's.

### Fixed
- **Windows: MSCC no longer crashes when its window is made very low.** It happened when the waterfall's time lines had no room, or when the spectrum was almost gone. The time lines are now left out when they don't fit, and a spectrum that is too low shows only its background until you make the window taller.

### Changed
- **First install, Windows and Raspberry Pi: the Phones volume starts at 30 instead of 100**, which could be loud. If you already use MSCC, your own volume is kept.
- **Windows install guide:** after installing .NET, click Retry; there is no need to start the setup again.

### Tested
- Windows: the fixed client ran on a radio with the window dragged as low as it goes. All automated client and server tests pass, and every file in the new packages was checked against the last release.
- Windows, first install (with R12-26-0): on a PC with MSCC, its settings, the .NET 9 Desktop Runtime and the 32-bit Visual C++ packages removed, setup, receive, TUN and the RADE window work, and the PSoC USB updater opens.
- **Not yet tested:** a first install on a Pi, a keyer update over WinUSB, and remote audio with the radio on another computer on .NET 9.

### Outstanding issues
- Black Pill 3.31: RIT also moves the transmit frequency, and split is ignored.
- Windows: after the radio's USB was unplugged or the radio was switched off and on, the spectrum and audio stay off until you Disconnect and Connect.
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.

## R12-26-0 — 2026-12-26  (WPF 12.26.0, same code as 12.25.2; Windows ms-sdr 3.246, recv 3.165, trans 3.186 unchanged; Pi mscc 1.0.130 with the same servers ms-sdr 3.242, recv 3.164, trans 3.176; PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

The installers were cleaned up. The client and the servers work as in R12-25-2. No radio firmware update needed if you have R12-20-1's.

### Fixed
- **Windows, new PC: the servers no longer need Microsoft's Visual C++ setups.** The two files they need are now installed with them.
- **Windows: Keyer Firmware Update finds a radio that uses Windows' own USB driver (WinUSB).** Before, it said "radio not found" with the Black Pill (since 3.17) and the `-WinUSB` PSoC firmware.
- **Windows: remote audio (`MsccRemotePhones.exe`) runs on .NET 9.** Before, it also needed .NET 8, which the install guide didn't mention.
- **Raspberry Pi, first install: the radio gets the factory calibration for its own model.** Before, a new Pi started with the IQ, power, frequency and amplifier values of one station.
- **Windows: a generic amplifier calibration is no longer installed.** On a new PC every band now starts as not calibrated.

### Changed
- **Windows: the PSoC USB updater moved** to `C:\mscc-net9\PSoC Firmware\PSoC Programmer\bootloader.exe`. It needs Microsoft's .NET Framework 3.5, off by default on Windows 10 and 11; the guide now says so.
- **Windows: files no longer needed are left out**, among them `mscc-init.exe` and `Initialize.bat`, which could erase your settings. The download is 58 MB instead of 104 MB. Installing over an older MSCC leaves the old copies in `C:\mscc-net9`; you can delete `utilities`, `mscc-init.exe` and `Initialize.bat` there.

### If you installed an earlier release and never calibrated
Your PC or Pi keeps the calibration values it was first installed with. **On Windows those give an amplifier full drive**, so calibrate it (AMP CAL tab) before you transmit with it. The reset buttons on the calibration tabs load the factory values, and set the amplifier to not calibrated; they also erase calibration you made yourself.

### Tested
- All automated client and server tests pass; every file in the new packages was checked against the last release.
- Windows: the new keyer tool finds a radio on WinUSB; the remote audio window opens with only .NET 9.
- **Not yet tested:** installing on a PC that never had MSCC, a first install on a Pi, a keyer update over WinUSB, and remote audio sound on .NET 9.

### Outstanding issues
- Black Pill 3.31: RIT also moves the transmit frequency, and split is ignored.
- Windows: after the radio's USB was unplugged or the radio was switched off and on, the spectrum and audio stay off until you Disconnect and Connect.
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.

## R12-25-2 — 2026-12-25  (WPF 12.25.2; everything else unchanged from R12-24-0: Windows ms-sdr 3.246, recv 3.165, trans 3.186; Pi mscc 1.0.129 with ms-sdr 3.242, recv 3.164, trans 3.176; PSoC firmware, Black Pill 3.31 and keyer 20261216)

Client only. No firmware update needed if you have R12-20-1's.

### Fixed
- **Filters are kept when MSCC restarts.** The saved Lo, Hi and CW filters were not always loaded: starting in USB or DIG-U could use the defaults, and after a band change an older setting could come back in any mode. Opening FREQ CAL from another mode no longer changes the saved CW filter.
- **The peak marker stays on the signal you right-click**, also when that signal stops sending. It used to wander from signal to signal. Right-click another signal to move it, or right-click the marker to remove it. Zoom in to pick between signals close together.

### Changed
- **USER button and band plan: CHU is replaced by RWM.** CHU (Canada) went off the air in June 2026. The button now steps through WWV on 5, 10, 15 and 20 MHz, RWM (Moscow) on 4.996, 9.996 and 14.996 MHz, then your own frequency.
- **WPF manual:** RADE and XFC explained, AGC release times, the mouse wheel on sliders, and the key jack on Legacy radios.

### Tested
- Windows, with a radio: filters over a restart in USB, DIG-U and CW, also after a band change; the peak marker; the three RWM frequencies.
- FREQ CAL and the saved CW filter: tested with a simulated radio only.

### Outstanding issues
- Windows: after the radio's USB was unplugged or the radio was switched off and on, the spectrum and audio stay off until you Disconnect and Connect.
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.

## R12-24-0 — 2026-12-24  (WPF 12.24.0; everything else unchanged from R12-23-3: Windows ms-sdr 3.246, recv 3.165, trans 3.186; Pi mscc 1.0.129 with ms-sdr 3.242, recv 3.164, trans 3.176; PSoC firmware, Black Pill 3.31 and keyer 20261216)

Client only. No firmware update needed if you have R12-20-1's.

### New
- **FreeDV Reporter: right-click a station to open its QRZ.com page** in your web browser. The radio does not tune. For a portable call such as W4MMP/P or VE3/W4MMP the home callsign's page opens. QRZ shows all of the station's details only when you are logged in there. Double-click still tunes, now with the left button only.

### Tested
- Windows: the QRZ page opens from the station list.

### Outstanding issues
- Windows: after the radio's USB was unplugged or the radio was switched off and on, the spectrum and audio stay off until you Disconnect and Connect.
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.

## R12-23-3 — 2026-12-23  (WPF 12.23.3; everything else unchanged from R12-23-2: Windows ms-sdr 3.246, recv 3.165, trans 3.186; Pi mscc 1.0.129 with ms-sdr 3.242, recv 3.164, trans 3.176; PSoC firmware, Black Pill 3.31 and keyer 20261216)

Client only. No firmware update needed if you have R12-20-1's.

### New
- **BASELINE AUTO: the noise floor stays at the same height on every band.** Tick AUTO beside BASELINE in the S/W window. The first time, the noise floor stays where it is on the screen; after that every band goes to that height, about a second after a band change. BASELINE then sets the height for all bands. The dB scale moves with it, and it holds still while you transmit. AUTO is **off** until you tick it, and MSCC remembers it. Untick it and each band has its own BASELINE again.

### Tested
- Proficio Legacy, Windows: AUTO on the air. Quiet and noisy bands, a crowded band, static crashes and transmit were also tested with simulated signals.

### Outstanding issues
- Windows: after the radio's USB was unplugged or the radio was switched off and on, the spectrum and audio stay off until you Disconnect and Connect.
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.

## R12-23-2 — 2026-12-23  (WPF 12.23.2; everything else unchanged from R12-22-4: Windows ms-sdr 3.246, recv 3.165, trans 3.186; Pi mscc 1.0.129 with ms-sdr 3.242, recv 3.164, trans 3.176; PSoC firmware, Black Pill 3.31 and keyer 20261216)

Client only. No firmware update needed if you have R12-20-1's.

### New
- **FreeDV Reporter: Msg column.** The station list shows each station's own message (name, town, antenna, "looking for DX"). Point at a long one to read all of it.
- **FreeDV Reporter: your own message.** Type it in the Message box and press Enter or SEND; CLEAR removes it. It is sent only while you report (REPORT ticked and RADE on). MSCC remembers it and sends it again each time you connect.
- **RADE microphone AGC.** An "AGC" box beside Mic EQ (TX) in the Remote Audio window. It evens out your microphone level by up to 12 dB either way and holds back the peaks, the same way as the AGC in FreeDV 3.0. It is **off** until you tick it, and MSCC remembers the box and the last gain.

### Fixed
- **No power in RADE after starting MSCC.** With RADE on when MSCC was last closed, and the servers on the same computer, the next start could leave the transmit audio on the wrong source: PTT gave no RF until RADE was turned off and on again. MSCC now sets it again 5 seconds after start. A PTT in those first 5 seconds can still give no power.

### Tested
- Proficio Legacy, Windows: RADE V2 on 20 m with AGC off and on, start with RADE on, own message on FreeDV Reporter.

### Outstanding issues
- Windows: after the radio's USB was unplugged or the radio was switched off and on, the spectrum and audio stay off until you Disconnect and Connect.
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.

## R12-22-4 — 2026-12-22  (WPF 12.22.4; Windows ms-sdr 3.246, recv 3.165, trans 3.186; Pi mscc 1.0.129 with ms-sdr 3.242, recv 3.164, trans 3.176; PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged from R12-20-1)

Update the radio firmware only if you don't have R12-20-1's yet.

### New
- **Transmit time limit.** After 10 minutes in transmit without a break, the radio goes back to receive and MSCC says so, whatever keyed it: PTT, TUN, VOX, foot switch or a CAT program. Set it on the SETTINGS tab, 0 to 30 minutes, 0 = off. It doesn't apply to CW sent with a key or the keyer. **If you make longer transmissions, change it.**
- **MSCC reconnects by itself** after a lost network connection and sends its settings again. Before, you had to Disconnect and Connect.

### Fixed
- **Radio left in transmit.** If MSCC was closed, crashed or lost the connection while transmitting, the radio could stay in transmit. The server now ends it. TUN off is never refused, and a client lost during a calibration no longer leaves the server in calibration.
- **USB fault between server and radio.** One failed exchange used to end the server. Now transmit is switched off, MSCC says "RADIO NOT ANSWERING", and the server tries for at least 30 seconds to reach the radio again and sends its settings back.
- **Only the connected client can operate the radio over the network.** Before, any device on the network could, transmit included. Programs on the server's own computer still work.
- **RADE V2 callsigns** decode from the start, and stay in the FreeDV Reporter report until that station stops.
- **CW filter off centre at 700 and 800 Hz pitch.** With the 200 Hz filter the signal was at the edge (700 Hz) or outside (800 Hz).
- **FM distorted** when tuned exactly on frequency.
- **Remote audio** no longer stops for about 2 seconds after a late or repeated packet.
- **Settings files** are saved in one step, and a damaged file no longer crashes a server.
- **Pi only: audio device lost.** If the radio's or operator's audio device goes away, the Pi servers open it again by themselves.

### Tested
- Proficio Legacy, Windows: receive in USB, LSB, AM and CW, RADE V2 with callsigns on the air, connection lost and back, USB unplugged and plugged in again, PTT, TUN, the time limit, closing MSCC while transmitting.
- **Not yet tested on a radio:** the Pi servers (they pass the automated tests), and the other PSoC firmware.

### Outstanding issues
- Windows: after the radio's USB was unplugged or the radio was switched off and on, the spectrum and audio stay off until you Disconnect and Connect.
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.

## R12-21-0 — 2026-12-21  (WPF 12.21.0; everything else unchanged from R12-20-1: Windows ms-sdr 3.245, recv 3.164, trans 3.185; Pi mscc 1.0.128 with ms-sdr 3.238; PSoC firmware Proficio Legacy 1.246, MKII PTT 3.253, MKII ATU 4.254, Geminus MKII 2.163, Geminus Legacy 5.161, Ultimus Legacy 6.246, Ultimus MKII PTT 8.253, Ultimus MKII ATU 7.254; Black Pill 3.31 and keyer 20261216)

Client only. No firmware update needed if you have R12-20-1's.

### Fixed (reported by AF5Z)
- **CW speed and pitch controls missing at start-up.** When MSCC started in CW, the CW SPEED / CW PITCH controls on the right panel stayed hidden until CW was clicked. They now show at start (FM controls the same).
- **NR level not kept over a restart.** The server keeps only one NR value (0 = off), so with NR off at closing the level went back to MED. The client now keeps the NR level (LOW / MED / HIGH) itself.

### Changed
- **External keyer: keyer-only controls greyed.** With "Use external electronic keyer" ticked, the right-panel CW SPEED and HOLD AUTO are greyed too, like SPEED and FARNSWORTH on the CW tab (the external keyer sets the speed). PITCH, HOLD and POTENTIA / QSK stay active; HOLD is set by hand. On a Legacy radio (no built-in keyer) the external keyer box itself is greyed, with a tooltip: it is always on there.

### Tested
- Ron's radio (Legacy 1.246, Windows): start in CW shows the CW controls; NR HIGH, NR off, restart = HIGH kept; keyer box, CW SPEED and HOLD AUTO greyed, PITCH and HOLD + / - work.
- AF5Z on air with R12-20-1 (monitor receiver, 14.050 MHz): transmit on frequency at pitch 400 / 600 / 700 / 800, RIT on VFO A, split to VFO B, CW bandwidth and pitch kept over a restart.

### Outstanding issues
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.
- If the radio is switched off and on while MSCC is running, it loses the CW pitch and transmit frequency. Disconnect and Connect again to send them.

## R12-20-1 — 2026-12-20  (WPF 12.20.1; Windows ms-sdr 3.245, recv 3.164 and trans 3.185 unchanged; Pi mscc 1.0.128 with ms-sdr 3.238; PSoC firmware Proficio Legacy 1.246, MKII PTT 3.253, MKII ATU 4.254, Geminus MKII 2.163, Geminus Legacy 5.161, Ultimus Legacy 6.246, Ultimus MKII PTT 8.253, Ultimus MKII ATU 7.254; Black Pill 3.31 and keyer 20261216 unchanged. R12-20-0 skipped so the release number matches the client.)

**Update the radio firmware with this release.** Without it, 400 Hz CW pitch is not set when MSCC starts.

### Fixed
- **400 Hz CW pitch at start-up.** The firmware started at the 400 Hz index with no pitch set, so 400 Hz alone was never applied and ms-sdr had to send 600 first. The firmware now starts with no pitch index, so the first pitch MSCC sends, 400 Hz too, applies. ms-sdr no longer sends 600 first. All PSoC firmware, Windows and Pi ms-sdr.
- **RIT works on VFO A only** (client). The RIT button, Clear and the slider are greyed while VFO B is selected and RIT is off there; back on VFO A the RIT setting comes back. In split, RIT moves only the VFO A receive frequency. Before, each VFO had its own RIT in the client but ms-sdr has one, and it was not sent again on a VFO switch.
- **CW bandwidth not kept over a restart** (client). The starting mode's saved filter settings (CW bandwidth, Lo / Hi cuts) were never loaded, so CW always started at 200 Hz. They are now loaded and sent at connect.

### Tested
- Ron's radio (Legacy 1.246, Windows): CW pitch, key, PTT, TUN, RIT on VFO A and B, split with the key in CW (quick split), A<>B, restart, Clear, CW bandwidth over a restart. Checked in the logs; the RF frequency was not measured.
- Not tested on a radio: the other PSoC firmware, the Pi servers.

### Outstanding issues
- Changing the frequency or the CW pitch while PTT is on, or during the CW hang time, leaves the radio transmitting on the old frequency until it returns to receive.
- If the radio is switched off and on while MSCC is running, it loses the CW pitch and transmit frequency. Disconnect and Connect again to send them.

## R12-18-3 — 2026-12-18  (WPF 12.18.3; Windows ms-sdr 3.244, recv 3.164 and trans 3.185 unchanged; Pi mscc 1.0.127 with ms-sdr 3.237; PSoC firmware Proficio Legacy 1.245, MKII PTT 3.252, MKII ATU 4.253, Geminus MKII 2.162, Geminus Legacy 5.160, Ultimus Legacy 6.245, Ultimus MKII PTT 8.252, Ultimus MKII ATU 7.253; Black Pill 3.31 and keyer 20261216 unchanged)

**Update the radio firmware with this release.** ms-sdr 3.244 / 3.237 needs the new PSoC firmware for RIT, split and transmit.

### Fixed (reported by AF5Z)
- **CW transmitted off from receive by the pitch.** The saved CW pitch was never applied when MSCC started, so ms-sdr and the radio used different pitches. Now the client saves the pitch and sends it at every connect, and ms-sdr applies it at start. 400 Hz now works too (ms-sdr sends 600 then 400, because the firmware only acts on a change). Windows and Pi.
- **RIT moved the transmit frequency, and split was ignored.** ms-sdr now gives the radio two frequencies: receive (dial + RIT) and transmit (dial, or VFO B in split). The radio switches between them itself at key down, PTT and TUN, and adds the pitch in CW. Nothing is sent over USB at key down. Windows and Pi ms-sdr, all PSoC firmware.
- **Sometimes no receive audio after CW** (all PSoC firmware): the audio mute command to the codec could fail without a retry. It now waits for the I2C bus and retries.

### Tested
- Ron's radio (Legacy 1.245, Windows ms-sdr 3.244): CW pitch 400 / 600 / 700 Hz at start, RIT +500 moves only receive, split with VFO B +1 kHz in CW and AM, CW key, PTT and TUN (TUN uses VFO B in split), no USB errors. Checked in the logs; the RF frequency was not measured.
- Not tested on a radio: the other PSoC firmware, the Pi servers.

## R12-17-3 — 2026-12-17  (WPF 12.17.3; Windows ms-sdr 3.240, recv 3.164 and trans 3.185 unchanged; Pi mscc 1.0.126 with ms-sdr 3.236; PSoC firmware Proficio Legacy 1.241, MKII PTT 3.250, MKII ATU 4.251, Geminus MKII 2.160, Geminus Legacy 5.158, Ultimus Legacy 6.241, Ultimus MKII PTT 8.250, Ultimus MKII ATU 7.251; Black Pill 3.31 and keyer 20261216 unchanged. R12-17-2 skipped so the release number matches the client.)

### Removed
- **Stored CW carrier.** With it on, a Legacy radio started with a comb of signals and wide noise in receive, and after a reconnect the radio stopped answering on USB until it was turned off (reported by AF5Z; seen again on Ron's radio with the same firmware). The cause is not found yet. The box is gone from the CW tab, and Start sets `CW_CARRIER=0` in `mscc.ini`, so a radio that had it on goes back to the PC sending the CW carrier, as before R12-17-0.

### Added
- **PTT in CW** (PSoC firmware): PTT puts the radio in transmit with no RF; keying while PTT is held sends CW as usual; releasing PTT returns to receive after the CW hold time. Only with QSK off (MKII). Before, PTT did nothing in CW.

### Fixed
- **CW with PTT on was 700 Hz high** (ms-sdr, reported by AF5Z). In CW ms-sdr moved the radio by the pitch on PTT, and the firmware moved it again at key-down. ms-sdr now leaves that to the firmware. Windows and Pi.
- **Closing MSCC with PTT on left the radio in transmit** (ms-sdr): it now sends PTT off to the radio when it stops. Windows and Pi.
- **The PA stayed on if PTT was released while tuned out of band** (all PSoC firmware).
- **Proficio Legacy 1.241: no transmit leftovers in receive** after PTT or TUN (non-QSK; as MKII 3.243).

### Tested
- Ron's radio (MKII with the PSoC daughter board, Legacy 1.241, Windows): PTT in CW goes to transmit without RF, keying with PTT held makes RF, release returns to receive; ms-sdr keeps the receive frequency with PTT on.
- Not tested on a radio: the transmit frequency on air, the other PSoC firmware, the Pi servers.

## R12-17-1 — 2026-12-17  (WPF 12.17.1, same code as 12.17.0; Windows trans 3.185, ms-sdr 3.239 and recv 3.164 unchanged; Pi mscc 1.0.125 with trans 3.174; PSoC firmware, Black Pill 3.31 and keyer 20261216 unchanged)

### Fixed
- **Stored CW carrier: no RF when you connected while already in CW** (reported by AF5Z). The transmit server loaded the carrier into the radio before it had set the transmit power, so the radio played silence until you left CW and came back. Now it waits for the power, and loads the carrier again whenever the power changes. Only radios with "Stored CW carrier" on (`CW_CARRIER` in `mscc.ini`) were affected. Windows and Pi.

### Tested
- A simulation of connecting in CW: the old code loads silence, the new code loads the carrier, and a power change loads a new one.
- Not yet tested on a radio.

## R12-17-0 — 2026-12-17  (WPF 12.17.0; everything else unchanged from R12-16-2: Windows ms-sdr 3.239, recv 3.164, trans 3.184; Pi mscc 1.0.124; PSoC firmware, Black Pill 3.31 and keyer 20261216)

### Added
- **CW tab: "Stored CW carrier" box.** With it on, the radio makes the CW carrier itself from a short piece the servers load into it, so the PC doesn't have to stream the carrier while you send CW. It is off unless you tick it. Until now it needed a hand-edited `CW_CARRIER=1;` line in `mscc.ini`; the box writes that line, and an existing line shows in the box. The change takes effect when the servers restart: MSCC asks to Disconnect and Connect if you are connected.
- The box is gray, with the reason under it, when the radio's firmware is too old for it (PSoC: Legacy 1.238, MKII PTT 3.247, MKII ATU 4.248, Geminus MKII 2.157, Geminus Legacy 5.155 or newer, Ultimus the same minor numbers; Black Pill 3.25 or newer) or when the servers run on another machine. On a Pi, set `CW_CARRIER=1;` in the Pi's `mscc.ini`.

### Tested
- Ron's radio (Black Pill, test firmware 3.34) on Windows: box off and on with Disconnect and Connect, carrier loaded into the radio on going to CW, normal power and a clean signal.
- Not tested on a radio: the stored carrier with Legacy, MKII ATU, Ultimus and Geminus firmware, and the gray box.

## R12-16-2 — 2026-12-16  (WPF 12.16.2; everything else unchanged from R12-16-1: Windows ms-sdr 3.239, recv 3.164, trans 3.184; Pi mscc 1.0.124; PSoC firmware, Black Pill 3.31 and keyer 20261216)

### Fixed
- **CW: clicking a signal on the spectrum or waterfall tunes to it** (reported by AF5Z). Before, the mouse code subtracted the CW pitch a second time: the frequency readout under the mouse was one pitch low (a signal at 7054.0 read 7053.4 at 600 Hz), and a click tuned one pitch low, so the signal ended up off the CW marker. Now the readout shows the signal's real frequency and a click puts it on the CW marker. The right-click peak marker had the same error and is fixed too. Other modes were not affected.

### Tested
- Ron's radio (Black Pill) on Windows, CW at 600 Hz, WWV 5 MHz carrier: dial at 5002.0, a click on the carrier tuned to 4999.988 kHz (12 Hz from the carrier).

## R12-16-1 — 2026-12-16  (WPF 12.16.1; Windows ms-sdr 3.239, recv 3.164, trans 3.184 unchanged; Pi mscc 1.0.124 with ms-sdr 3.235 and sdrcore-recv 3.162; PSoC firmware Proficio Legacy 1.240, MKII PTT 3.249, MKII ATU 4.250, Geminus MKII 2.159, Geminus Legacy 5.157, Ultimus Legacy 6.240, Ultimus MKII PTT 8.249, Ultimus MKII ATU 7.250; Black Pill 3.31; keyer 20261216)

### Changed
- **CW pitch choices are now 400, 600, 700 and 800 Hz** (were 400, 600, 800 and 1000 Hz; asked for by AF5Z). The client, the servers (receive filter, sidetone, transmit offset), every radio's firmware and the keyer all use the new list. A saved 800 Hz comes up as 700 Hz after the update: pick 800 again if you want it. Update the radio's firmware and the keyer too, or transmit and the keyer sidetone won't match the new pitch.
- **Messages say "Disconnect, then Connect"** where they said "Stop then Start" (audio settings, serial port settings, the CW tab's Legacy note, the external keyer prompt, the new server address prompt). The buttons are Connect / Disconnect (reported by AF5Z).

### Fixed
- **Black Pill 3.31: CW transmit follows the pitch.** Before 3.31 the pill always moved transmit by 600 Hz, whatever pitch was chosen, so at any other pitch it transmitted off the frequency you were listening on.

### Tested
- Ron's Black Pill radio on Windows (ms-sdr 3.239, pill 3.31, keyer 20261216): at 700 Hz the keyer sidetone is 700 Hz and a received carrier on the CW marker sounds the same as the sidetone. Transmit frequency not measured.
- The PSoC firmware with the new pitch list is not yet tested on a radio.

## R12-15-6 — 2026-12-15  (WPF 12.15.6; Windows ms-sdr 3.238, trans 3.184, recv 3.163 unchanged; Pi mscc 1.0.123 with ms-sdr 3.234 and MSCC Init 1.0.19; PSoC, Black Pill and keyer firmware unchanged)

### Changed
- **The servers set the CW keyer type from the radio's firmware** (Windows ms-sdr 3.238, Pi ms-sdr 3.234), so the Pi and a Windows PC that runs only the servers get it too. At start ms-sdr reads the firmware: a Legacy radio (Proficio, Geminus, Ultimus Legacy) always gets the external keyer (`PROFICIO-MKII=0`); an MKII radio gets its built-in keyer once when `mscc.ini` has `KEYER_AUTO=1` (the new-install template, or MSCC Init "Automatic"), and ms-sdr writes `PROFICIO-MKII=1;` `KEYER_AUTO=0;`. No `KEYER_AUTO` line (an older install): the setting is kept. The shipped `mscc.ini` (Windows and Pi) has `PROFICIO-MKII=0;` `KEYER_AUTO=1;`.
- **WPF 12.15.6:** when the servers have already switched, the client ticks or unticks "Use external electronic keyer" to match without the restart prompt.
- **Pi MSCC Init 1.0.19:** step 2 asks for the keyer type: Automatic from the radio's firmware (recommended), MKII built-in keyer, or External keyer (was a "Proficio MKII transceiver is attached" checkbox).

### Tested
- Windows (Proficio MKII PTT, ms-sdr 3.238, client 12.15.7 test build = same code): upgrade unchanged, no keyer line in the log; new-install settings: ms-sdr switched to the built-in keyer at start and rewrote `mscc.ini`, client matched it with no prompt.
- Pi proficio (mscc 1.0.123, same radio): upgrade unchanged; new-install settings: ms-sdr 3.234 switched to the built-in keyer once and rewrote `mscc.ini`. Installed on proficio, zero2 and mscc-zero2.
- Not yet tested on a Legacy radio. MSCC Init 1.0.19's keyer page tested by script (writes and reads back all three choices), not yet on screen.

## R12-15-5 — 2026-12-15  (WPF 12.15.5; Windows servers ms-sdr 3.237, trans 3.184, recv 3.163 unchanged; PSoC, Black Pill and keyer firmware unchanged)

### Changed
- **CW keyer type from the radio's firmware.** A new install starts with "Use external electronic keyer (legacy)" ticked (`PROFICIO-MKII=0` in the shipped `mscc.ini`). With Launch Servers on, MSCC reads the radio's firmware at connect: a Legacy radio (Proficio, Geminus, Ultimus Legacy) always gets it ticked, since it has no built-in keyer; on the first connect to an MKII radio MSCC unticks it once and asks to restart the servers. After that the user's choice is kept; an existing install keeps its setting. A PC that runs only the servers starts as Legacy: `Start-MsccServers.bat mkii` for an MKII radio. Before, every install started as MKII, so a Legacy radio's CW paddle setting was wrong until the box was ticked by hand (seen on AF5Z's Proficio Legacy).

### Tested
- On Ron's Proficio MKII PTT: upgrade kept the built-in keyer with no prompt; with the settings made to look new, the first connect switched to the built-in keyer, asked once to restart, and ms-sdr ran with `PROFICIO-MKII=1`; no prompt after that. Not yet tested on a Legacy radio.

## R12-15-4 — 2026-12-15  (WPF 12.15.4; Windows servers ms-sdr 3.237, trans 3.184, recv 3.163 unchanged; PSoC, Black Pill and keyer firmware unchanged)

### Fixed
- **Sound devices are saved by their full name.** Settings → Audio saved only the text before "(" (for example "Speakers"). With two devices named "Speakers (...)" the servers took the last one, which could be a virtual device: no receive audio (reported by AF5Z, "Speakers (Virtual Desktop Audio)"). Now the full name is saved (as Windows lists it, cut at 31 characters). Old short names are replaced with the full name at start when they fit exactly one device; if they fit more than one, the top line says "Setup needed: ... more than one 'Speakers' device" and Settings → Audio shows nothing chosen, so you pick yours. The Aud/Sys log shows what was done.

### Tested
- On Ron's PC: the four saved names were replaced with full names; with Launch Servers the servers found the same speaker (slot 9), mic, digital speaker and digital mic as before, and audio works. Bob's case (two "Speakers" devices) checked with a test list: flagged, nothing chosen.

## R12-15-3 — 2026-12-15  (WPF 12.15.3, same code as 12.15.2; Windows servers ms-sdr 3.237, trans 3.184, recv 3.163 unchanged; PSoC, Black Pill and keyer firmware unchanged)

### Fixed
- **Setup title shows the plain version.** The setup window said "12.15.2+9a0a668e…": the build added its git tag to the client's product version, which the setup reads. Now it says 12.15.3.
- **Install guide: .NET Desktop Runtime 9.** The Windows install guide now says to install Microsoft's .NET *Desktop* Runtime 9, both x64 and x86, before the setup. With only the plain .NET Runtime the setup opens the Microsoft page and stops at "Click Retry to continue" (reported by AF5Z).

### Tested
- Setup built and unpacked: it holds client 12.15.3, product version without the git tag.

## R12-15-2 — 2026-12-15  (WPF 12.15.2; Windows servers ms-sdr 3.237, trans 3.184, recv 3.163 unchanged; PSoC, Black Pill and keyer firmware unchanged)

### Added
- **RADE Mic EQ (TX):** in the Remote window, under Mic vol (RADE only): Low (below about 300 Hz), Mid (around 2 kHz) and High (from about 5 kHz), each -12 to +12 dB, off by default. It shapes your voice before the RADE encoder; the MIC bar, VOX and the per-over recordings see the EQ'd voice. RADE setups save it. A boost raises the mic peaks: watch the MIC bar and lower Mic vol if needed.

### Changed
- **Playback EQ** sliders look like the Mic EQ: a little shorter, with the dB value at the right, in 1 dB steps.

### Tested
- Mic EQ response measured offline with test tones: off or flat 0.0 dB; +6 dB gives 6.0 dB at 2 kHz (Mid), 5.5 dB at 50 Hz (Low), 4.4 dB at 7 kHz (High). One RADE over checked with the EQ ticked at flat. Not yet tested with a boost on the air.

## R12-15-1 — 2026-12-15  (WPF 12.15.1; Windows servers ms-sdr 3.237, trans 3.184, recv 3.163 unchanged; PSoC, Black Pill and keyer firmware unchanged)

### Fixed
- **Old firmware files are removed.** The installer never deletes files, so every release left its old PSoC, Black Pill and keyer firmware in `C:\mscc-net9` (for example Black Pill 3.16 to 3.27 next to 3.29, and the plain 3.248 files next to `-WinUSB` / `-Zadig`). The installer now carries a list of the current firmware files (`firmware-files.txt`), and the client deletes any other firmware file in those three folders when it starts. Tools and settings are not touched. After installing over an older MSCC, start the client once.

### Tested
- On a copy of an installed `C:\mscc-net9`: 46 old files removed, the current firmware and all tools kept; without the list nothing is deleted.

## R12-15-0 — 2026-12-15  (WPF 12.15.0, same code as 12.14.1; Windows servers ms-sdr 3.237, trans 3.184, recv 3.163 unchanged; PSoC firmware: same versions, now two files each)

### Changed
- **PSoC firmware comes as two files of each version** in `C:\mscc-net9\PSoC Firmware\<radio>\`: `-WinUSB` (Windows' own driver, no Zadig: the normal choice for MSCC) and `-Zadig` (keeps the Zadig driver, for programs that need it, such as HDSDR). Versions unchanged: Proficio MKII PTT 3.248, MKII ATU 4.249, Legacy 1.239, Geminus MKII 2.158, Geminus Legacy 5.156, Ultimus 8.248 / 7.249 / 6.239. Which one to pick: Burning PSoC Firmware guide, "WinUSB or Zadig: which file".

### Tested
- By Stew: stored CW carrier on a Proficio MKII PTT 3.248 works.
- The `-Zadig` files are the builds from before WinUSB with the new version number (2 bytes differ); not yet flashed on a radio.

## R12-14-1 — 2026-12-14  (WPF 12.14.1; Windows servers ms-sdr 3.237, trans 3.184, recv 3.163 unchanged; PSoC firmware unchanged)

### Fixed
- **Remote window volumes stick:** moving Play volume or Mic volume now also updates the setup in use (same path: Phones, Digital or RADE), like the EQ. Before, ticking RADE or switching between Phones and Digital put the setup's old volume back.

### Tested
- By Ron: RADE volume stays after unticking RADE or switching paths and coming back.

## R12-14-0 — 2026-12-14  (WPF 12.14.0; Windows trans 3.184, ms-sdr 3.237 and recv 3.163 unchanged; PSoC firmware unchanged)

### Changed
- **ALC meter shows dB of ALC** in Phones, like most rigs: 0 = your peaks stay under the ALC point, green 0-3 dB is the ALC zone, red 3-6 dB is too much. Digital unchanged.
- **Phones audio is plain Mic Gain again:** the R12-13-0 auto level is removed, so a louder voice drives harder and the ALC can show it. Remote Phones drive raised to match the local mic (a full-scale remote mic reached only about 5 dB of ALC).
- **Remote:** the main window's Phones Volume and Mic Gain are greyed; the Remote window's Mic vol sets your level, the servers' Mic Gain is held at 100 and your own value comes back when Remote is turned off. Volume stays live if the speaker is kept at the radio.

### Fixed
- The ALC needle no longer disappears when you change between Phones and Digital.

### Tested
- By Ron on the Pi Zero 2 W (Remote Phones): ALC reaches 7-11 dB when driven hard, needle pins; Phones sliders greyed and Mic Gain restored. RADE / Digital audio unchanged.

## R12-13-0 — 2026-12-13  (WPF 12.13.0; Windows servers ms-sdr 3.237, trans 3.181, recv 3.163 unchanged; PSoC firmware unchanged)

### Added
- **VOX:** talk to transmit. The servers listen to your mic in Phones and Remote Phones (USB, LSB, AM, FM); in RADE the client listens and ends the over with the RADE end of over. VOX button, threshold, hang time and a mic level bar at the bottom of SETTINGS → Audio. Pressing PTT during a VOX transmit makes it hand-keyed.
- **Phones auto level** (as RADE's): your voice is levelled while you transmit, so the Windows mic can stay at 100. Mic Gain sets the drive; the ALC starts at about Mic Gain 75.

### Changed
- **ALC meter is a peak meter:** 100 means your voice peaks reach the ALC point. Phones: green to 95, red above. Digital keeps its green / yellow / red.
- **Stored CW carrier in CW only:** `CW_CARRIER=1` now loads the carrier only in CW; `CW_CARRIER=2` keeps it in all modes (Pi Zero 2 W).
- FreeDV Reporter and the Tuning Knob minimize to the taskbar.

### Fixed
- **USB mic stuck at full scale** (cleared only by a replug): fewer stream restarts at start and a clean stream close at exit. A transmit with the mic is never cut by the stored CW carrier. Windows picks the right mic when two device names start alike.

### Tested
- By Ron on Windows (Proficio MKII PTT) and the Pi Zero 2 W (Remote Phones): VOX, PTT take-over, Phones auto level and ALC meter, CW carrier per mode, clean shutdown; RADE VOX on V1. Not yet tested on the Pi 5.

## R12-12-0 — 2026-12-12  (WPF 12.12.0; Windows servers and PSoC firmware unchanged)

### Added
- **Right-click mute** on the Phones and Digital Volume and Mic Gain sliders: the value box shows a red MUTE and the server gets 0, the slider keeps its level. Right-click again, or move the slider, to unmute. Disconnect and X put the real level back first (the server saves it). Digital mute is off while Remote is ticked, as those sliders are.

### Tested
- By Ron on Windows with the Proficio MKII PTT (PSoC 3.248): Volume mute and Mic Gain mute.

## R12-11-0 — 2026-12-11  (WPF 12.11.0; Windows servers ms-sdr 3.235, recv 3.163, trans 3.171; new PSoC firmware)

### Added
- **RADE on this PC:** with the servers on this PC (Launch Servers, or Host 127.0.0.1) the Remote button says **RADE** and opens a RADE-only window (no Phones / Digital choice, CAT stays on the servers' COM port). Before, Remote was greyed out with local servers, so there was no RADE.
- **RADE comes back on at start** if it was on when MSCC closed.
- **FreeDV Reporter follows RADE:** it closes when RADE turns off and comes back when RADE turns on (unless you closed it yourself).
- **RADE Cut** (RX/TX tab, 0 to -10 dB, default -6): sets the RADE level below SSB Power 100, which RADE mode sets by itself and puts back afterwards. Moving the SSB slider while in RADE sets the power for after RADE.
- RADE "Last heard" line, MIC bar mark at 0.4, own station gold in the reporter, Remote window without the log box (12.9.3 to 12.10.12).

### Windows servers
- The Pi server changes: foot switch RADE end of over (0.6 s hold), power settings sent to the client at connect, FM deviation 2.5 kHz below 29 MHz, two SWR meters (HF / LF) with readings to the client, stored CW carrier for PSoC firmware that has it, Geminus seen as PSoC, ALC 0 at power 0, AGC release from 50 ms.
- Settings folder back to `%LOCALAPPDATA%\MSCC-NET9` (Stew's 3.220 used `MSCC-Avalonia\server`, so the WPF client's local servers found no settings and ms-sdr crashed).
- ms-sdr logs every step of opening the radio over WinUSB and tries 5 times.

### PSoC firmware (new, not yet tested on a radio)
- Proficio Legacy 1.239, Geminus MKII 2.158, Proficio MKII PTT 3.248, Proficio MKII ATU 4.249, Geminus Legacy 5.156, Ultimus 6.239 / 7.249 / 8.248: no Zadig on Windows (WinUSB, as the Black Pill) and the stored CW carrier. Firmware updates still use the LOADER (no driver needed). The older firmware still works with this release.

### Tested
- By Ron with the Black Pill MKII (3.29) on Windows, servers on the same PC: RADE V1 QSO ("sounds fine"), foot switch end of over, SSB power 100 in RADE and back, reporter and RADE restart. The PSoC firmware is not tested on a radio.

## R12-09-0 — 2026-12-09  (WPF 12.9.0; Windows servers unchanged: ms-sdr 3.220, recv 3.158, trans 3.162)

### Fixed
- **Remote Playback EQ is remembered:** the setup in use now keeps the EQ you set, so going between Phones and RADE (or restarting) brings your last EQ back. Before, an older setup put its own EQ back on every switch.
- **RADE stays ticked** when you go Digital → Phones → Digital: the last RADE setup comes back instead of the plain Digital one.
- **AGC FAST RELEASE starts at 50 ms** (was 0). With the Pi receive server 3.161, a release of 0 ms no longer distorts strong signals; a saved 0 is raised to 50.

### Tested
- By Ron on the Pi servers (zero2): EQ and RADE choice stick; AGC FAST clean on strong signals in Remote Phones.

## R12-08-0 — 2026-12-08  (WPF 12.8.0; Windows servers unchanged: ms-sdr 3.220, recv 3.158, trans 3.162)

### Added
- **MIC line and level bar** in the Remote window while transmitting RADE: the live peak of your voice going into the RADE encoder ("MIC: peak -6 dB"), or "MIC: Clipping" and how many samples were cut, in red. The bar runs from -40 to 0 dB with a grey mark at -6 dB (where your loudest words should reach); green / amber / red, quick to rise and slow to fall, peak marker held 1 s. "MIC: -" when not transmitting.
- **Recording of each RADE over** (what the encoder heard), in `%LOCALAPPDATA%\MSCC-NET9\rade-tx`, newest 10 kept. Click the MIC line to open the folder.
- **Playback EQ in RADE**, for the decoded voice, with its own settings (Phones keeps its own). Plain Digital stays without EQ.
- **FreeDV Reporter sort is remembered:** click a column heading to sort, again to reverse; the window opens sorted the same way.

### Changed
- RADE status lines in the Remote window are larger. The RADE how-to text in the window is gone (it is in the WPF manual).

### Tested
- On the air in V1: a "raspy" report was traced to a Windows microphone level of 0 and an air cleaner; with the MIC bar the level was set so peaks reach about -6 dB. Clipping shows when driven hard. EQ, sort and bar checked by Ron.

## R12-07-2 — 2026-12-07  (WPF 12.7.2; Windows servers unchanged: ms-sdr 3.220, recv 3.158, trans 3.162)

### Added
- **RADE V2 callsign**, as FreeDV's RADE V2 work does it (freedv-backend, BSD-2): in V2 your callsign (the Callsign box in the FreeDV Reporter window, up to 32 characters with /) is sent all through each over, one bit per modem frame, about 4.5 s per 8 characters. The other station's callsign is decoded while it talks (about 5 s into its over) and shown as "heard"; an over shorter than about 5 s carries no callsign. The "heard" line is logged once per over; every decode goes to FreeDV Reporter with REPORT on.

### Changed
- The SNR on the "heard" line now updates with REPORT off too. Callsign box tooltip explains V1 / V2.

### Tested
- Offline: W4MMP decoded 5.3 s into the over down to about 9 dB SNR; 10-character calls 9 s, VE3/KG6AOV/MM 18 s; V1 unchanged. Not yet tested on the air against a FreeDV V2 station.

## R12-07-1 — 2026-12-07  (WPF 12.7.1; Windows servers unchanged: ms-sdr 3.220, recv 3.158, trans 3.162)

### Added
- **RADE V1 and V2:** the Remote AF window's tick is now **RADE voice**, with a **V1 / V2** box beside it. V1 is what most FreeDV stations send today (FreeDV 2.x); V2 is FreeDV 3.0 (beta). The two can't hear each other: pick the other station's version. Switching while RADE is on restarts RADE in the new version; the choice is saved, and setups save it too. FreeDV Reporter shows your mode as RADEV1 or RADEV2.
- **V1 callsign** (as FreeDV does it): your callsign (the Callsign box in the FreeDV Reporter window, up to 8 characters) goes out in the end of over. The callsign at the end of the other station's over is decoded: the status line shows "heard CALL" for 2 minutes, the logs say so, and with REPORT on it goes into your FreeDV Reporter report with the SNR. RADE V2 sends no callsign yet. Callsign code from freedv-backend (BSD-2, licence in the install folder).
- **Sync counters** under the RADE status line: syncs of 1 s or more (short false locks in brackets), the longest sync, the current one and the total time in sync. Click the line to reset.

### Tested
- On the air in V1: voice both ways, other stations see W4MMP in FreeDV Reporter's heard column, W4MMP decoded WA9WUD and KG5RF, sync counters. V2 unchanged from R12-06-0.

## R12-07-0 — 2026-12-07  (WPF 12.7.0; Windows servers unchanged: ms-sdr 3.220, recv 3.158, trans 3.162)

### Added
- **FreeDV Reporter** (qso.freedv.org): the **REPORTER** button beside RADE V2 voice in the Remote AF window opens a live list of FreeDV stations (press again to close; the button is green while it is open). It shows callsign, locator, frequency, mode, last transmit, what they hear (SNR) and the update time. **This band only** (on at first) shows just the band you are on and follows band changes. Stations on the air show in red. Double-click a station to tune to it.
- **Report your station:** type your callsign and grid, tick **REPORT**. While RADE V2 voice is on, the client sends your frequency, transmit on / off (mode RADEV2) and, while a RADE signal is in sync, its SNR every 10 seconds. Nothing is sent with RADE off. No chat, frequency requests or status messages.

### Tested
- Station list, band filter, red transmitting rows, double-click tuning, and our own report (callsign, grid, 14.236 MHz, RADEV2) seen on qso.freedv.org. Receive SNR reports not seen yet (need a RADE signal in sync).

## R12-06-0 — 2026-12-06  (WPF 12.6.0; Windows servers unchanged: ms-sdr 3.220, recv 3.158, trans 3.162)

### Added
- **RADE V2 digital voice** (FreeDV's radio autoencoder, beta) in Remote Digital: tick **RADE V2 voice** beside Digital in the Remote AF window, radio in USB. Your voice is encoded on this PC and sent as the RADE signal; received RADE is decoded to the phones (quiet until sync; the window shows sync, SNR and which way to move the dial). RADE has its own play / mic devices and its own setups (Phones, Digital and RADE each come back to the last setup used). Mic vol sets the voice level into the encoder; the RADE signal goes out at a fixed level, so the server ALC stays at 0 and SSB power sets the power.
- **End of over:** releasing PTT in RADE sends the RADE end-of-over frame before unkeying, so the other station drops sync at once; the PTT button is orange while it goes out (click PTT again to stay on the air). With the Pi servers (ms-sdr 3.232) the radio's PTT / foot switch does the same; the radio's PTT switch now also sends RADE.

### Changed
- AMP CAL button row and the Reset config text (12.6.1 build).

### Tested
- RADE on the air through the radio: transmit power, ALC, end of over (client PTT and foot switch, Pi servers). Not yet tested against another station running FreeDV RADE V2.

## R12-04-1 — 2026-12-04  (WPF 12.4.1; Windows servers ms-sdr 3.220, recv 3.158, trans 3.162)

### Changed
- **Windows servers updated to Stew's newest builds** (from his R12-03-0): ms-sdr 3.220 sends the SWR meter readings to the client by default (no `SWR_METER_TO_GUI=1;` needed), accepts any meter when no IP is set, and picks the HF or LF meter by band and radio (`SWR_METER_IP_HF=` / `SWR_METER_IP_LF=`). recv 3.158 and trans 3.162: same versions, his 2026-12-02 builds.
- WPF client: no code change since 12.4.0; renumbered 12.4.1.

### Tested
- Servers: Stew's builds, as he released them. Not yet tested here.

## R12-04-0 — 2026-12-04  (WPF 12.4.0; Windows servers unchanged: ms-sdr 3.219, recv 3.158, trans 3.162)

### Added
- **Quick split:** right-click SPLIT → QUICK SPLIT sets VFO B = VFO A + the offset (in VFO A's mode, same band only) and turns split on. The same menu picks the offset (−10 to +10 kHz, one value for all modes, saved as `QUICK_SPLIT_HZ`). VFO B shows a red **TX** while split is on.
- **XFC (listen on your transmit frequency):** with split on, right-click VFO B: you hear VFO B, its frame turns amber and shows **XFC**, and the mouse wheel tunes B. Right-click VFO B again to go back to VFO A; split stays on.
- **Band stack (Icom style):** each band keeps 3 spots per VFO (frequency, mode, filters). Leaving a band with its button stores where you were; pressing the same band button again steps to the next stored spot (the button shows ¹ ² ³). Right-click a band button to see the three and pick one, or Clear. GEN and CAT (WSJT-X) band changes don't use it.
- **Remote AF setups:** name and save the Remote AF settings (devices, levels, mute, EQ) with SAVE / SAVE AS / DELETE, and pick one from the list.
- **Favorites:** double-click a favorite (or press Enter) to recall it; the RECALL button is gone. FM favorites also keep the CTCSS tone and SIMPLEX (new Tone column).

### Changed
- **SAVE TO SKIN** moved from Settings to the S/W (spectrum / waterfall) window and shows the skin it saves into. A built-in skin asks for a name and makes a new skin.
- The FM power level from the server shows in the client (Pi ms-sdr 3.229 sends all power levels at connect).
- Remote AF: the mic is sent to the server's IPv4 address; a mic that can't start is shown in the Remote AF log.

### Fixed
- The log no longer repeats a line every second for the quiet SWR fault report.

### Tested
- On Ron's PC with the Pi servers (Zero, ms-sdr 3.229): each item above.

## R12-01-1 — 2026-12-01  (WPF 12.1.1; Windows servers unchanged: ms-sdr 3.219, recv 3.158, trans 3.162)

### Changed
- **No SWR meter settings in the client:** the SWR Meter section is gone from Settings (Enable external SWR meter, UDP listen port, HF / LF IP). The server (ms-sdr) reads the meter and sends the readings, the fault and RESET to the client; the client no longer listens to the meter itself or filters meters. Set the meter to broadcast to your network (UDP target x.x.x.255, port 6999). Two meters (HF and LF): `SWR_METER_IP_HF=` / `SWR_METER_IP_LF=` in the server's mscc.ini (Pi ms-sdr 3.227 and later).
- **Known gap:** the Windows servers in this installer (ms-sdr 3.219) send the meter readings only with `SWR_METER_TO_GUI=1;` in their mscc.ini, so with them the client shows SWR faults and RESET but no readings until the Windows ms-sdr sends them by default (Stew). With the Pi servers (ms-sdr 3.227) the readings show as before.

### Tested
- On Ron's PC with the Zero (ms-sdr 3.227): readings through ms-sdr, TUN, SWR fault (transmit blocked, TUN refused), RESET.

## R12-01-0 — 2026-12-01  (WPF 12.1.0; Windows servers ms-sdr 3.219, recv 3.158, trans 3.162)

### Changed
- **Windows servers updated (Stew's builds):** they catch up with the Raspberry Pi servers: FM transmit and receive filters, CTCSS tone and noise squelch (the TONE / SQL buttons now work on Windows), session release on Disconnect, SWR fault blocks transmit in the server, real SWR and S-meter to WSJT-X over CAT, stored CW carrier (`CW_CARRIER=1;`, off by default) and the remote mic buffer (`BUFFER_MS=` in `remote-mic.ini`).
- WPF client: no code change since 11.30.3; renumbered 12.1.0.

### Tested
- Servers: Stew's desk tests only (connect, SWR trip blocks transmit, CW). Not yet on the air with FM, session release or calibration writes.

## R11-30-3 — 2026-11-30  (WPF 11.30.3; Windows servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Changed
- **TX BW is remembered:** the transmit bandwidth you pick is saved (`TX_BW` in MSCC_Client.ini) and comes back at the next start.
- **TX BW warning:** picking 5.5 kHz shows "TRANSMIT BANDWIDTH NOW ABOVE BANDWIDTH NORMS". The change still happens; the warning is not shown when the saved value is loaded at start-up.
- **Remote window** keeps its place and size across restarts (`REMOTE_LEFT` / `TOP` / `WIDTH` / `HEIGHT`), unless that spot is off every screen.

### Fixed
- **Wrong-band frequency at connect** (for example an HF frequency on a Geminus): the client now sends one correction per episode instead of one for every frequency report, so a bad saved LAST_HF / LAST_LF can't keep re-sending (same fix as Avalonia 7c815f67).

### Tested
- Built and in use on Ron's PC (11.30.9, same code).

## R11-30-2 — 2026-11-30  (WPF 11.30.2; Windows servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Added
- **Save to Skin** (Settings → UI Appearance, next to Create Skin): saves the spectrum BACKGROUND (and its custom colour), FILL, LINE and the waterfall palette into the selected skin. Picking that skin later puts them back (the palette for both Proficio and Geminus). A built-in skin can't change, so it offers to save a new skin under a name you type. Create Skin's Save As keeps the current spectrum colours too, and Export / Import carry them in the .skin file (same file as MSCC Avalonia). Skins without saved colours leave the spectrum alone. Start-up keeps the colours you last used.

### Changed
- **S/W is a toggle:** the first press opens the Spectrum / Waterfall window and lights the bar, the second press closes it (it used to bring the open window to the front).

### Tested
- On Ron's PC: Save to Skin tried ("works fine"). The S/W toggle built and installed.

## R11-30-1 — 2026-11-30  (WPF 11.30.1; Windows servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Fixed
- **SWR meter entered by name** (for example `hf-swr-meter.local` in Settings): 11.30.0 compared the name with the meter's IP, so it threw away every report from the meter: no FWD / SWR readings, no red RESET after a trip, and the server kept transmit blocked (TUN did not key) until the meter was reset by hand. The name is now looked up first; if it can't be, every meter is taken, as before.

### Changed
- Remote Audio window: "VAC" dropped from the digital labels (DIGITAL RX, DIGITAL MIC TX, Mute digital play).

### Tested
- On Ron's PC with the radio: TUN keys, the meter readings are back, and a real trip shows the red RESET and clears with it.

## R11-30-0 — 2026-11-30  (WPF 11.30.0; Windows servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Added
- **FM TONE and SQL** (under SIMPLEX, FM only): **TONE** picks a CTCSS tone (67.0 to 254.1 Hz, or TONE off) sent with FM transmit, for repeaters that need one. **SQL** turns the FM noise squelch on or off (lit = on). Both are saved. They need the Pi servers in this release (ms-sdr 3.220, trans 3.167, recv 3.160); the Windows servers don't have them yet, and an older server ignores them.
- **PTT lit when WSJT-X keys the radio:** when WSJT-X or another CAT program transmits, PTT shows red and the meter shows FWD / SWR. PTT can't be clicked until it goes back to receive.

### Changed
- **SIMPLEX** is a light-bar button (it was a check box): lit = simplex.
- **SWR fault:** one SWR METER FAULT window per fault, and it no longer blocks the main window (a meter that kept flipping could stack 20 of them). The fault now clears only when the meter has said "no fault" for 3 seconds (or has gone quiet), not on one packet. RESET stays on the meter face for the whole fault. With two meters on, only the active one counts (LF on Geminus, HF on Proficio) when its IP is filled in Settings. A fault still forces receive, even with the SWR meter unticked in Settings.
- **Right panel:** the FM buttons show only in FM and CW SPEED / CW PITCH only in CW; NB / NR / AN have a NOISE heading; all headings are on the left. RIT and Clear sit side by side, and LOG moved to the bottom of the right panel.
- **Remote Audio window:** Playback EQ is in the PHONES RX box; the lower box is MIC TX.

### Fixed
- **CMP** and the COMPRESSION slider were greyed on Remote Phones when the local audio was left on Digital. They now follow the audio path in use.

### Tested
- On Ron's PC: SIMPLEX, the new layout and CMP on Remote Phones tried with the radio. TONE / SQL and the SWR fault changes built and installed; Stew tests FM on the air.

## R11-29-0 — 2026-11-29  (WPF 11.29.0; Windows servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Changed
- **Light bar = state.** The bar under a button now only shows on buttons that stay on or pick one of a group (bands, modes, PTT, TUN, AMP, NB, NR, LOG, S/W, KNOB, Remote and the like). Buttons that act once (A>B, B>A, A<>B, Clear RIT, Save settings, filters, Step, AGC, SAVE / RESET buttons, R and P on the CQ slots, the S/W window buttons and so on) have no bar, and their text is centred.
- **Input boxes:** text boxes, lists and the number boxes next to the sliders are dark grey with white text in every skin (they were white on the light skins). List rows go lighter grey on hover and when picked. The numbers in those boxes are white now (were green).
- **KNOB** has the light bar again: lit while the knob window is open. Click KNOB again, or close the knob with X, to close it.
- **Remote** is one of Phones / Digital / Remote: pressing Remote while it is on keeps Remote and brings its window up (it used to switch back to Phones or Digital). Close the Remote window with X, or pick Phones or Digital, to leave Remote.

### Tested
- On Ron's PC: buttons and input boxes looked at, Remote and the KNOB toggle tried with the radio.

## R11-28-2 — 2026-11-28  (WPF 11.28.2; Windows servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Added
- **AUTO TUN** (as in the original MSCC): right-click **TUN** to switch between TUN and AUTO TUN (saved). With AUTO TUN, a band change from a band button or from CAT (the Remote Audio CAT port or CAT on the server) tunes for 10 s by itself; the button counts down. Only on the MAIN tab, when connected, inside an amateur band, not while transmitting and not with an SWR fault. A TUN click, PTT, a calibration tab or Disconnect stops it early. Tuning across a band edge with the wheel, knob or spectrum does not start it.
- **Tuning knob:** **KNOB** on the VFO row opens a window with a big knob and the active VFO's frequency. Drag round it (about 100 steps a turn, faster spin = bigger steps) or roll the wheel over it (Ctrl = 10 steps); each step is the current STEP. It remembers its place.
- Colour chart (UI BACKGROUND / BUTTON / ACCENT CUSTOM): the client changes live while you move the sliders (Cancel puts the colours back), and **LINK** moves R, G and B together for grey scale.

### Fixed
- The colour chart window was cut off at the bottom (OK / Cancel hidden).

### Tested
- Knob, colour chart and AUTO TUN built and the knob drawn on Ron's PC; AUTO TUN not yet tried with the radio.

## R11-28-1 — 2026-11-28  (WPF 11.28.1; Windows servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Added
- **Skins** (from Stew's Avalonia 1.8.0) in Settings → SKINS: **Off** (the default: today's look, the UI Appearance colours work as before), **Steel**, **Classic**, **Dark**, **Olive**. A skin changes the faceplate, all text to one colour, the buttons, the tabs and the check boxes. While a skin is on, the UI Appearance colours are greyed out. TINT and BACKLIGHT are never changed by a skin.
- **Create Skin...**: make your own skin from three colours (face, text, buttons) with Hue / Saturation / Brightness or a hex code and a live sample. **Export...**, **Import...** and **Delete** work with `.skin` files, the same files MSCC Avalonia uses (saved in `%LOCALAPPDATA%\MSCC-NET9\skins`).
- **TINT** slider in Settings → UI Appearance: turns the colour of the backlit VFO and meter faces round the colour wheel (far left = the original amber).
- Every slider moves with the mouse wheel (Ctrl = bigger steps), including BACKLIGHT, TINT, the colour picker and the Remote Audio window.
- **Real SWR to WSJT-X** over the Remote Audio CAT port (it always read 1.25): the SWR the client shows from the WiFi meter, on transmit.

### Changed
- **Disconnect** tells the server the client is leaving, so the session is free at once (it took about 15 s). **Closing the window (X)** now does everything Disconnect does: remote receive audio off and the server back to its own audio, split off, then "leaving".
- Folder-style tabs: the selected tab joins its panel; the tab row draws the panel's top line. Under a skin the tab panels are see-through with an etched outline.
- The spectrum (MAIN, RX IQ, FREQ CAL) sits in a dark bezel like the VFOs.
- RX IQ tab is more compact so RESET ALL stays in view on a 1024-wide window.
- S/W and LOG windows: light-bar buttons, PowerSDR-style sliders, tighter spacing.

### Tested
- Ron's PC with the Zero 2 W servers: TINT, SWR 1.5 shown the same on the meter, client and WSJT-X (ATU bypassed), Disconnect and X with remote audio (server log: client leaving, recv remote audio off). Skins, editor, export / import / delete, tabs and spectrum bezel checked by launching the client on the PC (not connected); import / export file windows not tried.

## R11-28-0 — 2026-11-28  (WPF 11.28.0, now maintained by Ron; Windows servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Added
- **Backlit VFO faces:** cream LCD look, large MHz.kHz digits with smaller Hz digits, and a strip showing the US band-plan section (PowerSDR band text, e.g. "20M FT8"). Roll the wheel over a digit to tune that digit. A red dot marks the active VFO; the other one is dimmed.
- **Backlit meters:** the S-meter and ALC have the same cream face. The S-meter face reads S-METER, FWD / SWR, or SWR FAULT (red). **BACKLIGHT** slider in Settings → UI Appearance (20–100 %) dims the VFOs and meters together.
- **VFO button row** under VFO B: A>B, B>A, A<>B, SPLIT and STEP.
  - SPLIT receives on VFO A and transmits on VFO B, in VFO A's mode. **Same band only**: the power calibration, TX IQ and amplifier filters follow VFO A's band. Selecting VFO B, a band change, a cal / IQ tab or Disconnect turns it off.
  - STEP sets the wheel step over the spectrum / waterfall.
- CW tab: **REPEAT** play of a CQ memory with a pause of 1–30 s (keyer 20261126; a paddle tap stops it), and a prosign legend line.
- CW tab **HOLD** shows real milliseconds (the radio counts 10 ms units), ± steps of 50 ms. **AUTO** sets the hold between letter and word spacing from SPEED / FARNSWORTH.
- Phones is greyed out when the server is a Zero 2 W without a sound card (Pi ms-sdr 3.217+), and Digital is used.

### Changed
- Light-bar buttons and PowerSDR-style sliders throughout.
- RIT moved to the right panel with the CW controls, as a light-bar RIT button. LOG and Save settings moved to the left panel. The left-panel Step button was removed (STEP is on the VFO row).
- Tooltips wrap (max 420 px) and stay inside the window.

### Fixed
- Wheel tuning over the spectrum tunes the **active** VFO (it always tuned VFO A) and rounds to the step.
- FM: the −100 kHz repeater offset (Simplex unchecked) is used only on the 10 m repeater outputs, 29.610–29.700 MHz. Elsewhere FM is simplex and VFO B is left alone (it was set to A − 100 kHz on every band).

### Tested
- Ron's PC with the Pi servers (Proficio MKII, Black Pill): look, VFO row, A>B band fix, backlight. SPLIT and the FM change were built and checked off-screen, not yet tested on the air. Installer built on Ron's PC, not installed yet.

## R11-26-0 — 2026-11-26  (keyer firmware 20261126; WPF 11.26.0 = 11.25.1 renumbered; Windows servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Added
- Keyer firmware `Keyer-MCU-app-20261126.hex` in `C:\mscc-net9\Keyer Firmware\` (MKII daughter board): prosigns in the CQ memories, one character each: `*` = SK, `(` = KN, `&` = AS (`=` BT and `+` AR as before).
- Same keyer firmware: repeat play. The keyer can play a memory over and over with a pause of 1 to 30 s between plays, receiving during the pause; a paddle tap stops it. The client needs a Repeat control to use it (not in this client yet).

### Changed
- Windows installer `mscc-net9-R11-26-0-install.exe`. The client is the same as 11.25.1 with a new number; the Windows servers are the same as R11-19-2.

### Tested
- Keyer 20261126 in Ron's Proficio MKII (Black Pill, Pi): prosigns on the air, repeat play started and stopped with a paddle tap. Installer built on Ron's PC, not installed yet.

## R11-25-2 — 2026-11-25  (keyer firmware 20261125; WPF 11.25.2 = 11.25.1 renumbered; Windows servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Fixed
- Keyer firmware `Keyer-MCU-app-20261125.hex` in `C:\mscc-net9\Keyer Firmware\` (MKII daughter board): with Farnsworth on the paddles, a normal pause between letters no longer turns into a word space. The keyer now ends a word after a pause of 7 dits at the Farnsworth speed (646 ms at 13 wpm), the same at any character speed. Before, it was 5 dits at the character speed (330 ms at 18 wpm, 240 ms at 25 wpm), so letters were often sent as separate words.

### Changed
- Windows installer `mscc-net9-R11-25-2-install.exe`. The client is the same as 11.25.1 with a new number; the Windows servers are the same as R11-19-2.

### Tested
- Keyer 20261125 in Ron's Proficio MKII (Black Pill, Pi), measured from the radio's own keying: 18/13, 18/15, 20/15, 25/13 and 25/15 wpm, letters kept together, letter and word gaps as set. Installer built on Ron's PC, not installed yet.

## R11-25-1 — 2026-11-25  (Black Pill firmware 3.29; WPF 11.25.1 Launch Servers fix; Windows servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Fixed
- WPF 11.25.1: **Launch Servers is only for a Host on this PC** (127.0.0.1). With another Host (for example the Pi, `proficio.local`), MSCC unticks Launch Servers and greys it out, and Connect never starts servers on this PC. Before, a ticked box with a remote Host started the Windows servers anyway (they could not find the radio and showed warnings). Switching Host back to 127.0.0.1 makes the box clickable again; it stays unticked until you tick it.

### Changed
- Black Pill firmware 3.29 in `C:\mscc-net9\Black Pill Firmware\`: the pill's audio counters (`audio-stats.py`) count receive faults only. Receive packets missed while the radio transmits (and for 2 s after) are counted apart, with the transmit time. Nothing changes for operating.
- Windows installer `mscc-net9-R11-25-1-install.exe`. The Windows servers are the same as R11-19-2.

### Tested
- WPF 11.25.1 against the Pi servers (Ron): with Host `proficio.local` the box unticks and greys out, Connect starts nothing on the PC; Host 127.0.0.1 makes it clickable again. Black Pill 3.29 in Ron's Proficio MKII (Pi): FT8 and TUNE, transmit time counted as 52.9 s / 5 key-downs, the same as the server logs, receive drops 0. Installer built on Ron's PC, not installed yet.

## R11-25-0 — 2026-11-25  (Black Pill firmware 3.28; WPF 11.25.0 = 11.19.2 renumbered; Windows servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Changed
- Black Pill firmware 3.28 in `C:\mscc-net9\Black Pill Firmware\`: softer edges on the clock and data lines to the codec (LRCK, BCK, transmit data), so they ring less. Only Black Pill boards are affected.
- Black Pill updater (`Black Pill Firmware\stm32-app-flash.exe`): **no jumper needed.** **Burn application** now puts the pill into flash mode by itself, burns, waits for the radio and shows the new firmware version, as the Pi tool does. **List DFU devices** is now **Check Radio** (shows the running version, flash mode, or not found). A good burn is no longer reported as an error because of the normal "get_status" message. The BOOT jumper still works as a fallback.
- Windows installer `mscc-net9-R11-25-0-install.exe`. The client is the same as 11.19.2 with a new number; the Windows servers are the same as R11-19-2.

### Tested
- Black Pill 3.28 in Ron's Proficio MKII on Windows, flashed with the new updater (and burned again over itself from its window by Ron). Overnight 8.4 h (FT8, two TUNEs): no receive resyncs, no frame errors, no overruns. Still to come: Stew's scope check at the codec and a high-SWR TUNE. Installer built on Ron's PC, not installed yet.
- Added later the same day: the Ubuntu packages `mscc_1.0.105_amd64.deb` and `mscc-avalonia_1.7.08_amd64.deb` (Black Pill 3.28; servers unchanged), built by Ron, not yet installed on Ubuntu. Windows and Pi files unchanged.

## R11-24-0 — 2026-11-24  (Black Pill firmware 3.27; WPF 11.24.0 = 11.19.2 renumbered; Windows servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Changed
- Black Pill firmware 3.27 in `C:\mscc-net9\Black Pill Firmware\`:
  - HDSDR and Quisk work with the pill, as with the PSoC (SoftRock crystal, frequency format and start-up frequency).
  - Windows shows the pill's sound devices as `Line (Multus IQ Sound)` both ways (a PC that has seen an older pill may keep the old name `Line (Multus Sound)`; it is the same device), as the PSoC, with no audio enhancements or volume slider. After updating the pill, point MSCC (and HDSDR) at the new Line devices.
- Windows installer `mscc-net9-R11-24-0-install.exe`. The client is the same as 11.19.2 with a new number; the Windows servers are the same as R11-19-2.
- New guides: `docs/MSCC-Burning-Black-Pill-Firmware.md` and `docs/MSCC-Burning-PSoC-Firmware.md` (Windows, Pi, Ubuntu; updates and new chips). The Updating Firmware guide now points to them.

### Tested
- Black Pill 3.27 in Ron's Proficio MKII (Pi): ms-sdr reads 3.27, recv and trans find the radio. Not yet tested on Windows. Installer built on Ron's PC, not installed yet.

## R11-22-0 — 2026-11-22  (Black Pill firmware 3.25; WPF 11.22.0 = 11.19.2 renumbered; Windows servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Changed
- Black Pill firmware 3.25 in `C:\mscc-net9\Black Pill Firmware\`. The pill can store a CW carrier (one 1 ms block) and play it in CW instead of the transmit audio from the PC. It stays off until a server sends the block; today's servers don't, so the radio works as with 3.24.
- Windows installer `mscc-net9-R11-22-0-install.exe`. The client is the same as 11.19.2 with a new number; the Windows servers are the same as R11-19-2.

### Tested
- Black Pill 3.25 in Ron's Proficio MKII since 2026-11-21 (Pi: receive, FT8, CW, TUNE). Installer built on Ron's PC, not installed yet.

## R11-19-2 — 2026-11-19  (WPF 11.19.2 one-cable Digital TX guard; Windows servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Fixed
- Remote digital: a one-cable VB-Cable setup no longer sends a short burst of received audio at key-down. While keyed, MSCC stops playing receive audio into the cable, and it drops the first 400 ms of transmit audio after key-down. The mic is silent in Digital while not transmitting. When the mic goes from silence to live, the level ramps from 0 to full over 5 ms.

### Changed
- Windows installer `mscc-net9-R11-19-2-install.exe`. The Windows servers are the same as R11-19-1.

### Tested
- Installer built on Shack. Not installed on NEW-HP yet.

## Avalonia 1.7.08 — 2026-11-19  (not a new Windows installer; WPF and the Windows servers are unchanged)

### Fixed
- Connect no longer writes this client's saved settings over the server. The server's frequency, mode, filters, AGC, power, CW settings, and the rest stay, and the client shows what the server reports. Connect still sends spectrum resolution, spectrum smoothing, the audio route, and the noise blanker (the receiver starts with the blanker on until told).
- WSJT-X Mode (CAT) now changes the radio's mode, not only the on-screen label. DIG-U is used when Remote Digital is on.
- After connect, if the firmware or core version has not arrived in 2.5 s, MSCC asks whether to request it. No leaves the session running.
- Noise blanker limits match the controls: pulse 50–510 µs, threshold 1–1000, including values loaded from settings. A saved pulse below 50 becomes 50.
- A fresh band memory uses USB: 20 m at 14.074 MHz, 630 m at 474.2 kHz.

### Changed
- The transverter on/off report from the server is stored. There is no new control, and the report is not written back.
- The temporary microphone peak lines from 1.7.07 are gone. The digital transmit guard (400 ms silence, then a 5 ms fade) is unchanged.

### Tested
- Built on stew-HP (amd64). Stew has not run the checklist yet.

## Avalonia 1.7.07 — 2026-11-19  (not a new Windows installer; WPF and the Windows servers are unchanged)

### Fixed
- Remote Digital (WSJT-X): the wide noise bump at the start and end of TUNE and FT8. While Digital is not keyed the mic sends silence, so the radio's transmit buffer is empty at key-down. At key-down the mic stays silent for 400 ms, then fades in over 5 ms. At key-up it fades out over 5 ms, then silence. Receive playback is muted while keyed and comes back at key-up. Phones remote is unchanged.
- Remote Audio window: the control panels scroll and the log is a short box, so Mic and Mic vol stay reachable on a 1366x768 screen. The window is kept on the screen. Debug Log opens beside Remote Audio.

### Tested
- Built on stew-HP (amd64). Not smoked yet.

## WPF 11.19.2 — 2026-11-19  (drop-in built first; shipped in the R11-19-2 installer above)

### Fixed
- Remote digital: a one-cable VB-Cable setup no longer sends a short burst of received audio at key-down. While keyed, MSCC stops playing receive audio into the cable, and it drops the first 400 ms of transmit audio after key-down.
- The mic is silent in Digital while not transmitting, so the Pi's transmit buffer holds only silence at key-down.
- When the Digital mic goes from silence to live, including the end of the 400 ms dump, the level ramps from 0 to full over 5 ms instead of stepping.

### Tested
- Built on Shack as a drop-in to C:\mscc-net9. The installer is R11-19-2 above.

## R11-19-1 — 2026-11-19  (WPF 11.19.1 = 11.18.4 code, new number only; Black Pill 3.24; servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Changed
- New number only, to match the installer. Nothing changed for Windows; this release is for the Raspberry Pi (`mscc status` shows the installed versions, the servers carry their version number).
- From this release on, the release page carries every installer (also the unchanged ones), with a version table at the top; only the newest release and one earlier one are kept.

## R11-19-0 — 2026-11-19  (WPF 11.19.0 = 11.18.4 code, new number only; Black Pill 3.24; servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Changed
- Black Pill firmware 3.24: the radio also keeps the QRO (amplifier) calibration per band, as it already keeps the QRP and I/Q calibration. Only the Raspberry Pi servers use it so far (Pi ms-sdr 3.214 + trans 3.162); the Windows servers keep using `amplifier_cal.ini` and work with 3.24 as with 3.23.
- Nothing else changed for Windows. The other changes in this release are on the Raspberry Pi (CAT S-meter read, transmit stopped on a WiFi SWR meter fault).

### Tested
- Ron's rig (Proficio MKII with Black Pill 3.24) on the Pi: QRO cal copied into the radio, read back after a restart and after a rig power cycle; a 20 m recalibration reached the radio.
- The client and Windows servers are the same code as R11-18-4.

## R11-18-4 — 2026-11-18  (WPF 11.18.4, Stew's remote mic fix; Black Pill 3.23; servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Fixed
- Remote digital transmit no longer scrambles 10 ms microphone chunks when the capture thread wakes late. Buffers are handed out oldest first. The debug log adds late= and maxq=.

### Tested
- Built and smoked on Shack (spectrum analyzer, WSJT-X TUNE, drive and mic-gain sliders).

## R11-18-3 — 2026-11-18  (WPF 11.18.3 = 11.16.2 code, new number only; Black Pill 3.23; servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Changed
- New number only, to match the installer. Nothing changed for Windows; this release is for the Raspberry Pi transmit server 3.161 (QRP / QRO calibration files are written once per calibration, not at every pause of the slider).

## R11-18-2 — 2026-11-18  (WPF 11.18.2 = 11.16.2 code, new number only; Black Pill 3.23; servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Changed
- The client's title bar shows 11.18.2, to match the installer. R11-18-1 still showed 11.18.0. Nothing else changed from R11-18-1.

## R11-18-1 — 2026-11-18  (Black Pill 3.23 only; WPF 11.18.0 and servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Changed
- Black Pill firmware 3.23: the radio now shows up as "Multus IQ" (sound devices "Multus IQ Sound", "Multus IQ Receive", "Multus IQ Transmit"), the same names as the PSoC radios. It was "Multus Control" / "Multus Sound". MSCC finds the radio either way. Windows may keep showing the old names in Sound settings until you unplug the radio and plug it back in.

### Tested
- Ron's rig (Proficio MKII with Black Pill) on the Pi: the servers found the radio under the new name; receive, FT8 and calibration normal.
- The client and Windows servers are the same files as R11-18-0.

## R11-18-0 — 2026-11-18  (WPF 11.18.0 = 11.16.2 code, new number only; Black Pill 3.22; servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Fixed
- Black Pill firmware 3.22: the receive could also get stuck in a second way (spectrum all bright yellow, no audio), seen once during normal FT8 with no high SWR. The Black Pill now also watches the audio chip's frame errors and restarts the audio chip by itself, a little more thoroughly than 3.19 did. It loses about 0.2 s of receive and never does this while transmitting.

### Tested
- Ron's rig (Proficio MKII with Black Pill) on the Pi: about 10 TUNEs at SWR 2.3, up to 169 W. The Black Pill fixed the receive 7 times by itself and the spectrum stayed normal throughout. Both faked slip tests are fixed in about 0.2 s.
- Installer built from the R11-16-2 code; the client is only renumbered.

## R11-17-0 — 2026-11-17  (WPF 11.17.0 = 11.16.2 code, new number only; Black Pill 3.19; servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Fixed
- Black Pill firmware 3.19: after a TUNE into a high SWR the radio's receive could get stuck (spectrum all bright yellow, S-meter S9+40, no audio) until NRST on the Black Pill. The receive data had slipped one bit. The Black Pill now notices this and restarts its audio chip by itself, losing about 0.1 s of receive. It never does this while transmitting.

### Tested
- Ron's rig (Proficio MKII with Black Pill) on the Pi: a faked slip was fixed in about 0.2 s; no false restarts at power-up, server restart, band changes or TUNE; receive normal.
- Installer built from the R11-16-2 code; the client is only renumbered.

## R11-16-2 — 2026-11-16  (WPF 11.16.2; servers unchanged: ms-sdr 3.214, recv 3.155, trans 3.159)

### Fixed
- The filter passband is a 12% sky-blue tint; dB grid now drawn through the passband, so the band stays visible on light and dark backgrounds and signals inside the filter stay readable.
- The "Orange filter edges" comment was wrong; the edges were already sky blue RGB(32,176,255). The comment now says sky blue. Colour unchanged.

### Tested
- Built and smoked on Shack. Installer `mscc-net9-R11-16-2-install.exe` (Stew); installed on Ron's PC, versions checked.

## Avalonia 1.7.06 — 2026-11-16  (not a new Windows installer; WPF and the Windows servers are unchanged)

### Fixed
- The filter passband on the spectrum is much more transparent (fill reduced from B+30/G+40/R+70 to B+5/G+10/R+16), so signals inside the filter stay clearly visible, like PowerSDR.
- The filter edge lines are sky blue RGB(32,176,255), matching WPF. They had been orange because DrawVLine's (b,g,r) arguments were swapped.

### Tested
- Built and smoked on Ubuntu amd64. Pi arm64 package not built in this step.

## Avalonia 1.7.05 — 2026-11-16  (not a new Windows installer; WPF and the Windows servers are unchanged)

### Fixed
- Avalonia packages 12.1.1 → 12.1.6. The 12.1.1 X11 event loop kept the client busy while idle (about half a core on the Pi even when not connected). Ron measured idle 0.2–0.3 % on 12.1.6.
- The AGC button no longer shows SLO at every start. It now keeps SLO / MED / FST from the saved level.
- CMP is greyed and not clickable in Digital, like WPF. It still turns off when you enter Digital, and comes back for Phones.

### Tested
- Built and smoked on Ubuntu amd64. Pi arm64 package not built in this step.

## R11-16-1 — 2026-11-16  (ms-sdr 3.214, Black Pill 3.17; client 11.15.0 unchanged)

### Changed
- ms-sdr 3.214 talks to the radio through the Zadig driver (libusb-win32) or Windows' own WinUSB
  driver and picks the right one by itself (Zadig first). New file next to it: `libusb-1.0.dll`.
- Black Pill firmware 3.17: the radio asks Windows for WinUSB itself, so it needs no Zadig.
  New Black Pill bootloader (ST-Link, new boards): flash mode also needs no Zadig.

### Fixed
- WiFi SWR meter on Windows: the meter link failed at start-up, so the meter never got the
  "tuning" flag and could trip during an ATU tune.

### Tested
- Ron, Proficio MKII with Black Pill 3.17: WinUSB and Zadig, receive, TUNE with the meter,
  QRP and AMP calibration. PSoC radio on 3.214: asked of Stew.

## PSoC firmware — 2026-11-16  (released in R11-16-0)

### Changed
- USB product name is "Multus IQ" on all eight radios: Proficio Legacy 1.237, Ultimus Legacy 6.237, Geminus Legacy 5.154, Geminus MKII 2.156, Proficio MKII PTT 3.246, Proficio MKII ATU 4.247, Ultimus MKII ATU 7.247, Ultimus MKII PTT 8.246.
- The three MKII trees forward 0x9D SET_PADDLE_FARNSWORTH to the keyer PIC.

### Tested
- Keyer PIC update tested on all MKII radios and works.
- Geminus Legacy 5.154 is built but not hardware-tested.
- Shack TUNE bursts were the PC/USB cable, not the firmware.

## WPF 11.15.0 — 2026-11-15  (not a new Windows installer; drop-in to C:\mscc-net9)

### Fixed
- QRP CAL CALIBRATE and TX/TUNE now set mode TUNE and send 0xA6 before 0xAC, and restore the previous mode on stop, leaving the tab, disconnect, or close. AMP CAL leave-tab already stopped TX; disconnect and close now use that same leave path.

### Changed
- QRP CAL and AMP CAL use the current VFO if already on that band, else last-used, else the main-tab button default. QRP sends 0xA1 then 0xB6. AMP uses the same picker, then 0xB6, 0xF9 and 0xFA. Opening the tab auto-selects the band. Last-used is not overwritten during cal. LF not yet tested on Geminus.

## Avalonia 1.7.04 — 2026-11-15  (not a new Windows installer; WPF and the Windows servers are unchanged)

### Changed
- QRP CAL and AMP CAL now use the last frequency tuned on that band (or the current VFO if you are already there, or the main-tab default if the band has not been used). Opening the tab auto-selects the band you were on. The freq box and the transmit frequency stay the same. Tested on Ubuntu (Ultimus MKII). LF not yet tested on Geminus.

### Fixed
- AGC FAST RELEASE is 0–2000 ms in steps of 10, like WPF, including the view-model and settings clamps (was 0–100 on the slider, 0–1000 in the clamps). The value is kept after a reload. Mouse wheel on this slider is one notch = 10 ms.

### Known
- Leaving the AMP CAL tab while still keyed does not yet force-stop AMP TX (QRP leave-tab already does). Do not jump from AMP to QRP while keyed.

## Avalonia 1.7.03 — 2026-11-15  (not a new Windows installer; WPF and the Windows servers are unchanged)

### Added
- Main-window sliders move one SmallChange per mouse-wheel notch, like WPF (RIT step 10, IQ sliders step 1). AGC FAST RELEASE was left at 0–100 in this build; Ron has since confirmed 0–2000 ms, step 10, for a follow-up.

### Fixed
- QRP CAL CALIBRATE and TX/TUNE now set mode TUNE and send 0xA6 before keying 0xAC, and restore the previous mode on stop, leaving the tab, or disconnect. That stops phone audio on the tune carrier.

## R11.14.3 — 2026-11-14  (`mscc-net9-R11-14-3-install.exe`, title bar 11.14.3)

### Fixed
- RX I/Q calibration: ending a session (leaving the RX IQ tab, pressing START again, disconnecting or closing) now tells recv to forget the band, so later I/Q changes can't land on that band without pressing RX IQ START first. recv 3.155 also forgets it when you change band.
- ms-sdr 3.213 and trans 3.159 unchanged.

## R11.14.2 — 2026-11-14  (`mscc-net9-R11-14-2-install.exe`, title bar 11.14.1)

### Fixed
- Spectrum and waterfall: a carrier on the tuned frequency now sits on the centre line at every zoom. Before, it was hidden just left of the line at 1x and one pixel right of it at 4x. Peak markers use the same maths.
- ms-sdr 3.213: in AM the carrier sat about 140 Hz left of the centre line; it is now on centre (the AM receive offset is now 12000 Hz, as in every other mode).
- recv 3.154 and trans 3.159 unchanged.

## R11.14.1 — 2026-11-14  (`mscc-net9-R11-14-1-install.exe`, title bar 11.13.6)

### Changed (servers)
- ms-sdr 3.212: the CAT commands TX0; and TX1; now key the radio, the same as TX;. Programs that send TX0; or TX1; now key. The transmit audio still comes from the source the client chose.
- Client unchanged (11.13.6); recv 3.154 and trans 3.159 unchanged.

## R11.13.5 — 2026-11-13  (`mscc-net9-R11-13-5-install.exe`, title bar 11.13.6)

### Changed (client)
- Clear RIT now only puts the RIT offset back to 0; the RIT box stays on.
- RIT is kept across restarts: the RIT box and the offset are saved and sent to the servers when you connect.
- Servers unchanged (ms-sdr 3.211, recv 3.154, trans 3.159).

## R11.13.4 — 2026-11-13  (`mscc-net9-R11-13-4-install.exe`, title bar 11.13.4)

### Added (client, Remote Digital: WSJT-X on this PC, radio on another computer)
- WSJT-X PTT = RTS (or DTR) now works in Remote Digital, as it does locally. Turn on the PTT line box in Settings → COM Port (PIN=1).
- WSJT-X right-click Tune works in Remote Digital: TUN comes on and stops by itself after 10 s, or at a second right-click (same as local).
- The Remote window's CAT line shows which PTT works: "PTT: CAT or RTS" or "PTT: CAT (PTT line off in Settings)".
- The Remote window keeps its devices by name, separately for Phones and Digital, and remembers Phones or Digital for the next start.

### Fixed
- Settings → COM Port: the PTT line box was turned off at every start (comm-port.ini got PIN=0). This also affected local PTT by RTS.
- Changing the COM port, baud rate or PTT line in Settings while in Remote Digital now applies at once.
- ms-sdr 3.211: PTT by DTR (PIN=2) never keyed; it does now. The log shows the real Windows error when the CAT port can't be opened.
- recv 3.154 and trans 3.159 unchanged.

## R11.13.3 — 2026-11-13  (`mscc-net9-R11-13-3-install.exe`, title bar 11.11.4)

### Changed
- Black Pill flasher (`stm32-app-flash.exe`): the hint in its window now gives the real steps (fit the BOOT jumper, press NRST, burn, remove the jumper, press NRST). It used to say "hold KEY (PA0) + NRST".
- New guide: Updating Firmware (`docs/manuals/MSCC-Updating-Firmware.pdf`): PSoC, Black Pill and keyer on Windows and the Pi.
- Everything else unchanged from R11-13-2 (servers ms-sdr 3.209, recv 3.154, trans 3.159).

## R11.13.2 — 2026-11-13  (`mscc-net9-R11-13-2-install.exe`, title bar 11.11.4)

### Fixed (servers: ms-sdr 3.209, recv 3.154, trans 3.159)
- Server pop-up messages: the queue held 50-byte slots (its sizes were swapped), so a long message ran into the next one and a second pop-up close behind the first could be lost.
- Heat sink temperature averaging: a reset cleared only part of the stored readings.
- ms-sdr start-up: if startup.ini had no FREQUENCY= or MODE= line, a random value was used; now 0.
- recv: an unknown low-cut value left the filter edge unset; it now keeps the current one.
- Log lines print 32-bit numbers with the right format (log text only).
- The recv and trans start-up log lines show the real version (were fixed text: recv 3.151, trans 3.158).
- Client and firmware unchanged.

## R11.12.9 — 2026-11-12  (`mscc-net9-R11-12-9-install.exe`, title bar 11.11.4)

### Changed
- Installing over an existing MSCC-NET9 now updates it in place, with no "uninstall MSCC-NET9?" question.
- New page in the setup wizard: "Your settings are kept. Installing, updating or uninstalling MSCC-NET9 does not touch your settings. They are stored separately in %LOCALAPPDATA%\MSCC-NET9".
- Tested: fresh install, install again, uninstall (settings kept).
- Everything else unchanged from R11-12-6. (R11-12-7 and R11-12-8 were test builds, not released.)

## R11.12.6 — 2026-11-12  (`mscc-net9-R11-12-6-install.exe`, title bar 11.11.4)

### Changed
- Black Pill app flasher (`Black Pill Firmware\stm32-app-flash.exe`): **List DFU devices** and **Burn application** now say "No Black Pill in flash mode found. Fit the BOOT jumper and press NRST (LED B), then try again." when the pill is not in flash mode (List used to show only the dfu-util copyright text). The dfu-util copyright text is no longer shown.
- Everything else unchanged from R11-12-5.

## R11.12.5 — 2026-11-12  (`mscc-net9-R11-12-5-install.exe`, title bar 11.11.4)

### Added
- Uninstaller: MSCC-NET9 now appears in Windows Settings → Apps & features, and `C:\mscc-net9\Uninstall.exe` removes the program files and shortcuts. Your settings in `%LOCALAPPDATA%\MSCC-NET9` are kept. Tested: install, uninstall, install.
- Everything else unchanged from R11-12-4.

## R11.12.4 — 2026-11-12  (`mscc-net9-R11-12-4-install.exe`, title bar 11.11.4)

### Changed
- Black Pill app flasher (`Black Pill Firmware\stm32-app-flash.exe`): refuses to run while the MSCC servers are running ("close them"), like Keyer Firmware Update. Its file box lists only `BlackPill-25MHz-<version>-app.bin`; the bootloader files (`-boot-app.bin`, `bootload-PA8.bin`, ST-Link only) are refused.

### Fixed
- Keyer Firmware Update: the running-servers check missed `mscc-recv.exe` and `Mscc-trans.exe` (it only caught `ms-sdr-MKII.exe`).
- Client, servers and all firmware unchanged from R11-12-3.

## R11.12.3 — 2026-11-12  (`mscc-net9-R11-12-3-install.exe`, title bar 11.11.4)

### Added
- PSoC radio firmware with the keyer update over USB (same as Black Pill 3.16), for the radios with the daughter board: Proficio MKII PTT 3.244, Proficio MKII ATU 4.245, Geminus MKII 2.154, Ultimus MKII PTT 8.244, Ultimus MKII ATU 7.245. **Not tested on a radio yet** (Stew is testing). Nothing else changed in them.
- Keyer Firmware Update: its message for older radio firmware now lists these versions.
- Client, servers, Black Pill and the other PSoC firmware unchanged from R11-12-2.

## R11.12.2 — 2026-11-12  (`mscc-net9-R11-12-2-install.exe`, title bar 11.11.4)

### Fixed
- Keyer Firmware Update (`keyer-flash-gui.exe`): no more blank command windows flashing up when it starts and at each button (the check for running servers now runs hidden).
- Everything else unchanged from R11-12-1.

## R11.12.1 — 2026-11-12  (`mscc-net9-R11-12-1-install.exe`, title bar 11.11.4)

### Added
- Keyer firmware update over USB, no PICkit: `C:\mscc-net9\Keyer Firmware\` holds `keyer-flash-gui.exe` (Start menu **Keyer Firmware Update**), `keyer-flash.exe` (command line) and the keyer files `Keyer-MCU-app-20261112.hex` (for the update tool) and `Keyer-MCU-full-20261112.hex` (PICkit only: bootloader + app). Close the servers first; the tool refuses while they run. Keyer settings and CQ memories are kept. The keyer needs the new bootloader put on once with the PICkit (the full file).

### Changed
- Black Pill firmware 3.16 (`BlackPill-25MHz-3.16-app.bin` / `-boot-app.bin`): passes the keyer update through to the keyer chip (USB opcode 0x9F). Nothing else changed.
- Client, servers and PSoC firmware unchanged from R11-11-5.

## R11.11.5 — 2026-11-11  (`mscc-net9-R11-11-5-install.exe`, title bar 11.11.4)

### Changed
- Black Pill firmware files now carry their version, like the PSoC files: `BlackPill-25MHz-3.15-app.bin` and `BlackPill-25MHz-3.15-boot-app.bin` (were `app-firmware-async.bin` / `boot-app-firmware-async.bin`). Same firmware (3.15). `bootload-PA8.bin` is unchanged. The ST-Link script's `-Image combined` picks the newest versioned file.
- Manuals: a "Firmware update required" note: upgrade the radio firmware for your transceiver (the calibration is now stored in the radio).
- Client and servers unchanged from R11-11-4.

## R11.11.4 — 2026-11-11  (`mscc-net9-R11-11-4-install.exe`, title bar 11.11.4)

### Added
- S/W window: new SPECTRUM SIZE slider (20–80 %) under Climbing. It sets how much of the display height the spectrum uses; the waterfall gets the rest. Default 40 % (was fixed at 38 %). One setting for all bands, saved.

## R11.11.2 — 2026-11-11  (`mscc-net9-R11-11-2-install.exe`, title bar 11.11.2)

### Changed
- Power meter: the dial is now labelled in watts and picks a full scale of 10, 20, 50, 100, 200, 500 or 1000 W (was ×1 / ×10 / ×100). About 110 W now reads on the 200 W scale, just past the middle, instead of near the bottom of the 1000 W scale.
- RX IQ START: the client now says "receive" before it sends the band. After a TX I/Q calibration, RX IQ START could retune to the TX calibration frequency and put the transmit server in TUNE.
- ms-sdr 3.208: WSJT-X right-click Tune (CAT `AC111;`) now gives a 10-11 s tune carrier, the same as the client's TUN button (SWR meter tune flag first, then RF; back to the old mode after). The client shows "Server owns TX" while it runs.

## R10.13.2 — 2026-10-13  (`mscc-net9-R10-13-2-install.exe`, title bar 10.13.2)

### Changed
- RX IQ tab: RESET ALL is now labelled APPLY ALL (it copies the current value to all bands). START now reads ACTIVE while a session runs. Cancelling APPLY now says the value was not saved.

## R10.13.1 — 2026-10-13  (`mscc-net9-R10-13-1-install.exe`, title bar 10.13.1)

### Changed
- S/W window: REFRESH is now SMOOTHING. It sets the host's spectrum smoothing (0 = light, higher = calmer; default 3) and the spectrum and waterfall always run at full speed (no more dropped frames). The waterfall therefore scrolls faster than with the old REFRESH 3-4.
- Waterfall: new lines now appear at the top and move down (Falling) by default. Tick "Climbing" for the old direction. Existing settings are moved to Falling once.
- S/W window: BASELINE and the waterfall HIGH / LOW / GAIN / ZERO are remembered per band (bands with different noise keep their own settings). A band you have not adjusted keeps the current values.

## R10.13.0 — 2026-10-13  (`mscc-net9-R10-13-0-install.exe`, title bar 10.13.0)

### Changed
- TX ALC is always on. The ALC button is gone from the TX tab; the transmit server ignores an "ALC off" from older clients.
- Volume and mic gain (phones and digital): the slider settings are now saved on the host a few seconds after you stop moving them, and come back after a restart.
- Transmit server 3.147, ms-sdr 3.183 (Windows).

## R10.11.3 — 2026-10-11  (`mscc-net9-R10-11-3-install.exe`, title bar 10.11.3)

### Changed
- S-meter: the needle now moves smoothly in fractions of an S unit (6 dB per unit up to S9, 10 dB per unit above) instead of jumping a whole S unit. The digital readout still shows whole units (S9, S9+10) or dBm.
- S-meter: the receive server measures average power instead of the block peak, smoothed (fast rise, 0.3 s fall) and rounded to the nearest dB. Noise reads steadier and a little lower; a steady carrier reads the same.
- Receive server 3.147 (Windows).

## R10.11.2 — 2026-10-11  (`mscc-net9-R10-11-2-install.exe`, title bar 10.11.2)

### Fixed
- Spectrum: no more dark hole (or spike) in the middle of the spectrum and down the waterfall at VFO -12 kHz. The noise there is now levelled to match its surroundings.
- Spectrum: after a transmission the middle of the spectrum no longer shows a dip that takes many seconds to fade.

### Changed
- Spectrum smoothing (PANADAPTER_AVERAGE in user_controls.ini): 0 looks as before; 1 to 100 give a calmer trace at full frame rate (time constant = value x 0.025 s, e.g. 9 = 0.225 s). Signal levels are unchanged. The waterfall is smoothed the same way.
- Receive server 3.146 (Windows). Client unchanged apart from the version number.

## R10.11.1 — 2026-10-11  (`mscc-net9-R10-11-1-install.exe`, title bar 10.11.1)

### Added
- S-meter: click the digital readout to switch between S units (S9+10) and dBm (-63 dBm). The choice is remembered.

### Fixed
- Spectrum and waterfall: a steady signal no longer dips by 10-15 dB (and its waterfall line no longer breaks up) as you tune, at any zoom. Each screen pixel now shows the strongest point it covers instead of a single sample.
- Spectrum dB scale now matches real dB: a 20 dB change in signal moves the trace 20 dB (it moved only about 10 to 15 dB before), so one dB CAL holds at every level. The receive server's spectrum averaging no longer adds gain.

### Changed
- SPECTRUM RESOLUTION is fixed at Max (3200) and the selector is gone from the S/W controls. A saved Normal/High setting is ignored. Use the spectrum zoom to see more detail.
- At 1x zoom the noise floor on the spectrum looks slightly higher and smoother than before (same signal levels).
- On first start, dB CAL, the spectrum GRID MIN and the waterfall LOW/HIGH are reset once to new defaults (centre −83.6, GRID MIN −155, waterfall −150…−40), because the old values were set for the old scale. Signals now stand about twice as far above the noise floor, and the floor reads lower (about −140). Set dB CAL once with a known signal if you need exact levels.
- Receive server 3.145 (Windows). Install the client and the servers together (this installer does both).
- S-meter S units now round to the nearest unit (S9 is -76 to -73 dBm; it used to show S9 down to -78).
- Spectrum dB CAL centre set from a signal-generator step test (-70 dBm reads -70 with the trim at 0).

## R10.8.1 — 2026-10-08  (`mscc-net9-R10-8-1-install.exe`, title bar 10.8.1)

### Fixed
- MSCC no longer stops with "Server Not Responding" (keep-alive) or "SDRcore-trans initialization FAILED" when an audio device is missing or wrong. The transmit and receive servers check the saved device before opening it.
- RX IQ tab now works on 2200 m and 630 m (Geminus); it used to say "INVALID BAND (GENERAL)".

### Changed
- The radio's own **Multus IQ Sound** device is no longer offered in any audio list (it must never be used as a speaker or mic).
- Only **Operator Out** (speaker) is required to Start. Operator Mic, Digital Out and Digital Mic have a **(none)** choice, and the COM port is optional (blank = CAT off, no pop-up). Anything missing shows as a short orange setup note under Start.
- With no mic set, PTT in a voice mode shows "Set up audio (Mic) in the Settings tab to transmit voice." and does not key; DIG-U with no Digital Mic shows a similar message. TUNE and CW still key, and Remote audio is not affected.
- Note: if an older install saved a shortened mic name (for example "Line "), pick the mic again in SETTINGS.
## R10.4.0 — 2026-10-04  (`mscc-net9-R10-4-0-install.exe`, title bar 10.4.0)

### Fixed
- Saving calibration from a remote client now saves correctly on the radio host.

### Changed
- Spectrum: the receiver now removes the DC offset from the raw I/Q (DC blocker), which removes the spur that used to appear about 12 kHz below the VFO at the source. The old "notch" that blanked that spot on the display is gone.
- Spectrum: the FFT now uses the full sample block, so strong signals look narrower with less wide "skirt". Expect signal and noise levels on the spectrum to read slightly higher than before.

## R10.2.0 — 2026-10-02  (`mscc-net9-R10-2-0-install.exe`)

### Added
- **Save settings** now saves the calibration (TX IQ, QRP power and amplifier power) on the computer that runs the radio servers, filed under the radio line in use. This works for a local radio and for a client connected to a remote host.

## R10.1.2 — 2026-10-01  (`mscc-net9-R10-1-2-install.exe`)

### Added
- **Save settings** button: copies the live TX IQ, QRP and amplifier calibration for the connected radio into a per-radio store. Changing to a different radio puts the old radio's calibration away and loads the saved (or factory) calibration for the new one; starting again on the same radio keeps the live calibration.
- QRP CAL, AMP CAL and TX IQ tabs show "When done, press Save settings."

### Changed
- The **Save settings** button now sits at the bottom of the right panel, directly under LOG.
- QRP and QRO (amplifier) power calibration is now written by the transmit server once the slider has settled; a missing QRP table is no longer filled with a generic default.
- Shorter tooltips on Save settings and the calibration tabs.

## R9.30.4 — 2026-09-30  (superseded, no longer in this folder)

### Changed
- **PAN RESOLUTION** renamed **SPECTRUM RESOLUTION** (800 / 1600 / 3200). Label and tooltip only; your saved setting is kept.

## R9.30.1 – R9.30.3 — 2026-09-30  (superseded, no longer in this folder)

### Changed
- CW tab: unused **PHONES** checkbox removed. POTENTIA / QSK stays.
- POTENTIA / QSK tooltip now reads "Amplifier PIN diode T/R switching".
- Spectrum spur notch sized to the spectrum resolution (later replaced by the DC blocker in R10.4.0).

### Fixed
- FREQ CAL: pressing STOP a second time while a stopped run is still finishing no longer ends the clean-up early.

## Not yet in an installer / upcoming
- Spectrum: each display point showing the strongest FFT bin it covers (done on the Raspberry Pi servers; not yet ported to the Windows servers, and the client still draws one data point per pixel).

Earlier changes: see git history.
