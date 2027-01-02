# MSCC for Windows (WPF): Manual

![MSCC for Windows (WPF)](images/main-window.png)

Client version 1.2.3. Draft, 2027-01-02.

<div style="page-break-after: always"></div>

**Contents** (click a heading to go to it)

[TOC]

<div style="page-break-after: always"></div>

## Part 1: The main window and the MAIN tab

![The main window, connected to a radio on the same PC, receiving WWV on 5 MHz](images/main-window.png)

*The main window, connected to a radio on the same PC, receiving WWV on 5 MHz*

The main window has three columns:

- **Left rail:** server connection, audio, filters, zoom and Save settings.
- **Center:** the meters and VFOs at the top, the band buttons, then the tabs. The MAIN tab holds the spectrum and waterfall.
- **Right rail:** the operating controls: PTT, TUN, power, modes, noise controls, CW, RIT and LOG.

Both rails stay on screen whatever tab is open.

**Buttons**

- A button that stays on or off has a thin light along its bottom edge. Dark = off. Lit in the theme color = on or selected. Red = a transmit switch that is on (PTT, TUN, AMP).
- A button with no light acts once each click: copy, step a value, open a window.
- A dimmed button isn't available right now.
- Colors follow the skin chosen in SETTINGS; the pictures here use the default.

**Right-click.** These controls do something different with a right-click. Each one is described in its own section below.

- VFO B: XFC, Transmit Frequency Check (listen on the transmit frequency while split is on).
- SPLIT: the Quick split menu.
- Band buttons: the band stack menu.
- TUN: switches between TUN and AUTO TUN.
- Spectrum and waterfall: the peak marker.

**Sliders.** Point at a slider and turn the mouse wheel to move it one small step at a time; you don't need to click it first. This is the easy way to set an exact value: the RIT slider, for example, moves 10 Hz per step. You can also drag the slider.

**Tooltips.** Rest the mouse on any control to see a short description.

**RADE.** You will see this name on several controls. RADE (Radio Autoencoder) is a digital voice mode for HF from the FreeDV project. You talk and listen as on SSB, but your voice goes out as a digital signal, and the other station needs RADE too. If you don't use digital voice, you can ignore the RADE controls. See RADE voice in Part 7.

---

## 1. Left rail

![Left rail (Remote on, so Phones and Digital are dimmed)](images/main-left-rail.png)

*Left rail (Remote on, so Phones and Digital are dimmed)*

### SERVER

**Connect / Disconnect**  
Click Connect to connect to the radio. If Launch Servers is checked, Connect also starts the servers on this PC. While connected the button reads Disconnect. Click it to disconnect (and to stop the servers that Connect launched).

**"Multus IQ" in the Windows eject list**  
Windows lists the radio as "Multus IQ" under Safely Remove Hardware. You don't need to eject it: close MSCC, then unplug or switch off the radio. If you eject it by accident, unplug the USB cable and plug it in again, then click Disconnect and Connect in MSCC.

**Setup note (orange text)**  
Appears under Connect when something isn't set up yet, for example no speaker chosen in SETTINGS → Audio, or no COM port. It disappears when everything is set.

**Auto Start**  
Checked: MSCC presses Connect by itself when the window opens.

**Launch Servers**  
Checked: Connect also runs the radio servers on this PC, and Disconnect stops them. Leave it unchecked if the servers are already running, for example on a Raspberry Pi. It only applies when Host is this PC (127.0.0.1). Typing another Host turns it off.

**Host**  
The address of the computer running the servers: 127.0.0.1 for this PC, or the Pi's address or name. The change takes effect at the next Connect. The arrow beside it lists recent hosts.

**Port**  
The servers' port, normally 8888. It can't be changed while connected.

### Audio levels

**Phones: Volume and Mic Gain** (0-100)  
Speaker or headphone volume, and microphone level, for the Phones audio path (your voice in USB, LSB, AM and FM). Mic Gain sets how hard your voice drives the transmitter; watch the ALC meter while you set it. While Remote is on, both sliders are greyed: the Remote window's **Mic vol** sets your mic level, the servers' Mic Gain is held at 100, and your own Mic Gain comes back when Remote is turned off. Volume stays live only if the Remote window keeps the speaker at the radio, and then sets that speaker. Click the number beside a slider to mute it; the number changes to MUTE. Click again, or move the slider, to unmute.

**Digital: Volume and Mic Gain** (0-100)  
Receive level to your digital program (WSJT-X and so on), and transmit level from it. Grayed while Remote is on. Click the number beside a slider to mute or unmute it, as in Phones.

### AUDIO

**Phones**  
Use your speaker or headphones and microphone.

**Digital**  
Use the virtual audio cable for a digital program. Selecting DIG-U mode switches here by itself. While Remote is on, Digital closes Remote and takes local Digital.

**Remote** / **RADE**  
With the servers on another computer, this button says **Remote**: it makes this PC the operator position for that radio and opens the Remote Audio window. See the Remote Operation guide.

With the servers on this PC (Launch Servers checked, or Host 127.0.0.1), the same button says **RADE**: it turns on RADE voice and opens the RADE window. See RADE on this PC in Part 7.

Click the button again to bring its window to the front. To leave, click Phones or Digital, or close the window.

### FILTERS

**Lo**  
Low edge of the receive filter. Each click steps 75 → 100 → 200 → 300 → 500 Hz, then back to 75.

**Hi**  
High edge of the receive filter. In DIG-U: 1.0k, 1.4k, 2.4k, 2.7k, 3.0k, 4.0k, 5.5k. In other modes: 2.4k to 5.5k. In AM the filter is plus and minus the Hi value around the carrier. FM always uses at least ±5.5 kHz.

**CW**  
CW filter width. Each click steps 1.8 kHz → 400 Hz → 200 Hz.

Lo, Hi and CW are remembered for each mode and each band.

### SPECTRUM ZOOM

A slider from 1× to 4×. It magnifies the spectrum and waterfall around your frequency. It changes only the picture, not what the radio receives.

### Save settings

Keeps a copy of this radio's calibration files on the host computer, for radios that can't store calibration themselves. Current firmware keeps QRP CAL, TX IQ and RX IQ in the radio. Some radios keep AMP CAL too (see **AMP CAL**).

---

## 2. Meters

![S-meter, VFO A, VFO B with the VFO buttons, and the ALC meter](images/main-meters-vfos.png)

*S-meter, VFO A, VFO B with the VFO buttons, and the ALC meter*

### S-meter (left of VFO A)

Shows received signal strength.

**Reading box**  
The number under the needle. Click it to switch between S units (S9, S9+10) and dBm. MSCC remembers your choice.

**HOLD**  
Checked: the needle falls back slowly when the signal drops. Unchecked: it follows the signal instantly.

**Peak**  
Checked: an orange needle holds the highest reading for about 2 seconds, then falls.

**Legend on the face**  
S-METER on receive. With a Wi-Fi SWR meter set up, the meter becomes a power meter while you transmit: the legend reads FWD and the reading box shows SWR.

**SWR fault**  
If the SWR goes above the meter's limit, the legend reads SWR FAULT, the reading box turns into a red RESET button, and transmit is blocked: PTT, TUN, 2 TONE and the calibration carriers go off and stay off. Fix the cause, then click RESET.

### ALC meter (right of VFO B)

Shows how much the ALC is turning your transmit signal down, like the ALC meter on most rigs. It rests at zero on receive. The needle follows the peaks: it jumps up at once and falls back slowly. HOLD and Peak work as on the S-meter.

- **Phones (voice):** marked 0 to 6 dB of ALC. 0 means your voice peaks stay below the ALC point: no ALC, clean audio. Green (0-3 dB) is the ALC zone: set Mic Gain (Mic vol in Remote Phones) so loud words show a little ALC there. Red (3-6 dB) is too much: it sounds squashed and lifts the background noise. The needle stops at 6 dB.
- **Digital:** shows how much the ALC is cutting, 0 to 20 dB on the 0-100 scale. Keep it low: green 0-20, yellow 20-50, red above 50.
- **CMP on:** the compressor raises the quiet parts, so expect more ALC; lower Mic Gain if it sits in the red.

---

## 3. VFOs

### VFO A and VFO B

Each VFO is a lit display with:

- the frequency: large digits for MHz and kHz, small digits for Hz
- the mode (LSB, USB, DIG-U, CW, AM, FM)
- a strip at the bottom naming the US band plan section, for example "20m CW"
- the RIT offset in red, shown only while RIT is on

**Click** a VFO to make it the active one. The active VFO has a red dot; the idle one is dimmed.

**Mouse wheel over a digit** tunes that digit up or down. Digits to its right go to zero.

Each VFO remembers its own band, frequency, mode and filters.

**VFO B right-click: XFC.** XFC stands for Transmit Frequency Check, the name Icom uses. With SPLIT on, right-click VFO B to listen on VFO B, the transmit frequency. VFO B gets an amber frame and shows XFC, and the wheel tunes VFO B. Use it to find a clear spot or to hear who the DX station is working. Right-click VFO B again to go back to listening on VFO A. Without SPLIT on, the right-click does nothing (the log says "turn SPLIT on first").

**TX mark on VFO B.** While SPLIT is on, VFO B shows TX: you transmit on VFO B.

### VFO buttons (under VFO B)

**A>B**  
Copies VFO A's frequency and mode to VFO B.

**B>A**  
Copies VFO B's frequency and mode to VFO A.

**A<>B**  
Swaps VFO A and VFO B, frequency and mode. Both VFOs must be set. The radio retunes to whatever the active VFO now holds.

**SPLIT**  
Receive on VFO A, transmit on VFO B, in VFO A's mode. Both VFOs must be on the same band. Split turns off if you select VFO B, open a calibration or IQ tab, disconnect, or change band on either VFO. SPLIT is also lit when FM repeater offset is in use (FM with SIMPLEX off).

**SPLIT right-click: Quick split menu**

- **QUICK SPLIT: B = A + offset**: sets VFO B to VFO A plus the offset, in VFO A's mode, and turns split on, in one click. It refuses if VFO B would land outside VFO A's band.
- **Quick split offset**: choose the offset: -10, -5, -2, -1, +1, +2, +3, +5 or +10 kHz. The default is +1 kHz. MSCC remembers it.

**KNOB**  
Opens or closes the tuning knob window. Spin the knob with the mouse, or roll the wheel over it. Each step tunes the active VFO by STEP, about 100 steps a turn. A fast spin tunes faster. KNOB is lit while the window is open.

**STEP** (the button showing the step size)  
The tuning step for the mouse wheel over the spectrum and the KNOB. Each click steps 1 Hz → 10 Hz → 100 Hz → 1 kHz → 10 kHz → 100 kHz.

A>B, B>A, A<>B and SPLIT are grayed on the calibration and IQ tabs, and in FM while the repeater offset is in use.

---

## 4. Band buttons

![Band buttons (15 m selected; 2200 and 630 are dimmed on a Proficio) and the tabs](images/main-bands-tabs.png)

*Band buttons (15 m selected; 2200 and 630 are dimmed on a Proficio) and the tabs*

**2200, 630, 160, 80, 60, 40, 30, 20, 17, 15, 12, 10**

Click a band to go there. You return to your last frequency, mode and filters on that band. The first visit goes to the bottom of the band (2200 m: 136.000 kHz, 630 m: 474.200 kHz).

Bands your radio can't use are grayed: Proficio and Ultimus are HF (160 to 10 m); Geminus is 2200 and 630 m.

**Band stack.** Each band keeps up to three spots (registers), each with a frequency, mode and filters. VFO A and VFO B each have their own.

There is no save button. When you leave a band with a band button, the spot you were on goes into register 1 and the older ones move down to 2 and 3.

To fill the three registers (20 m as the example):

1. Click **20**, then set the first frequency, mode and filter.
2. Right-click **20** and choose **Clear (keep register 1)**. Your current spot is now register 1 and the other two are empty.
3. Set the second frequency, mode and filter. Click another band, then click **20** again.
4. Set the third frequency, mode and filter. Click another band, then click **20** again.

All three are now filled, with the newest in register 1.

To use them, click the band you are already on to step to its next register, or right-click the button and pick one. When a band has more than one register filled, its button shows which one you're on, for example "20²".

Good to know:

- If you tune somewhere new and click the same band button, the new spot replaces the register you are on. It does not fill another one.
- If you tune somewhere new and change bands, the new spot goes into register 1 and the oldest one drops off.
- Spots within 100 Hz of each other in the same mode count as the same spot.
- The registers hold your most recent spots. For a frequency you want to keep, use the FAVORITES tab.

**Band button right-click: band stack menu.** It lists the band's three registers with frequency and mode. Click one to go straight there, even from another band. **Clear (keep register 1)** empties registers 2 and 3; if you are on that band, your current spot becomes register 1. The menu heading shows whether it is VFO A's or VFO B's band stack.

If AUTO TUN is set (see TUN), changing band starts a 10-second tune.

**USER**  
General coverage and time stations. Each click steps to the next station:

- Proficio and Ultimus: WWV 5, 10, 15 and 20 MHz; RWM (Moscow) 4.996, 9.996 and 14.996 MHz; then USER, your own frequency, which MSCC remembers.
- Geminus: 198, 660 and 880 kHz broadcast carriers.

These are good references for FREQ CAL. RWM sends a plain carrier for the first minutes after each hour and half hour; use it for FREQ CAL then. The button shows the station you're on.

---

## 5. MAIN tab: spectrum and waterfall

![Spectrum and waterfall; the shaded strip is the receive passband](images/main-spectrum.png)

*Spectrum and waterfall; the shaded strip is the receive passband*

The spectrum (top) and waterfall (below) are centered on the active VFO.

**Clocks**  
Local, UTC and WWV time above the spectrum; UTC is over the center line. Turn them on with TIME DISPLAY in the S/W window. LOCAL and UTC are the computer's clock. Dates are month/day/year (12/30/26). WWV is the time received over the air from the WWV time station:

- **WWV AM REQUIRED:** tune to WWV (2.5, 5, 10, 15, 20 or 25 MHz, within 100 Hz) and select AM.
- **SEARCHING...:** MSCC is reading the time code. This usually takes 3 to 5 minutes, longer when the signal is weak or fading.
- **Time and date (UTC):** received from WWV. If the signal fades, the clock runs on for up to 10 minutes, then searches again.

Tuning away, changing the mode or transmitting starts the search over. The volume and mute don't matter. MSCC never sets the computer's clock. The servers must be as new as the client; with older servers WWV AM REQUIRED always shows.

**Shaded band**  
Your receive filter passband.

**Hover**  
A line follows the mouse and shows the frequency under it and its offset from your frequency.

**Left-click**  
Tunes to that spot. With AUTO SNAP on (S/W window) the frequency rounds to 1 kHz, 500 Hz or 100 Hz (not in CW). In CW it allows for your CW pitch, so the clicked signal lands on your tone.

**Right-click: peak marker**  
Marks the signal under the pointer and shows its frequency and level at the top left. The marker stays on that signal, also when it stops sending. Zoom in to pick between signals close together. Right-click another signal to move the marker, or right-click the marker to remove it. It doesn't change your frequency. Turn it on with PEAK MARKER in the S/W window.

**Mouse wheel**  
Tunes the active VFO by STEP, when the pointer isn't on a button or slider.

---

## 6. Right rail

![Right rail in USB (the FM and CW controls appear only in those modes)](images/main-right-rail.png)

*Right rail in USB (the FM and CW controls appear only in those modes)*

### Top buttons

**PTT**  
Transmit on and off. Red while transmitting. It also turns red when WSJT-X or another CAT program keys the radio; it is then locked until the radio returns to receive. With RADE voice on, PTT turns orange for about half a second after you release it, while the end of over goes out (see RADE voice in Part 7).

**TUN**  
A steady carrier at Tune power for tuning an antenna tuner or amplifier. Red while on. Click again to go back to your mode. TUN goes off by itself when you change the band or the VFO.

**TUN right-click: TUN / AUTO TUN**  
Switches the button between TUN and AUTO TUN. With AUTO TUN, every band change (band button, band stack or CAT) on the MAIN tab, inside an amateur band, tunes for 10 seconds by itself. The button counts down ("AUTO 7"). Click TUN or PTT to stop it early.

**SLO / MED / FST**  
AGC speed: how quickly the receiver gets its gain back after a strong signal. Each click steps slow → medium → fast.

- SLO: 2,000 ms
- MED: 1,000 ms
- FST: set by the AGC FAST RELEASE slider, 50 to 2,000 ms

**AMP**  
On: power follows the AMP CAL table, to drive an external amplifier. Multus amplifiers need about 75% drive; full 5 W overdrives them. Off: normal QRP, up to 5 W, with no limit for an amplifier. Keep AMP on whenever the amplifier is in line. Red while on. QRP CAL and TX IQ are grayed while AMP is on, and AMP CAL while it is off.

**CMP**  
Speech compressor on and off. Grayed on the Digital audio path.

**S/W**  
Opens the Spectrum / Waterfall Controls window. Click again to close it.

### Sliders

**Power** (0-100%)  
Drive power for what you're doing. The label follows the mode: TUNE POWER, CW POWER, AM CARRIER, FM POWER, or SSB POWER (LSB, USB and DIG-U). With AMP off, 100% is your QRP CAL power (5 W); with AMP on, the AMP CAL table sets the drive. These are the same settings as on the RX/TX tab.

**COMPRESSION** (0-24 dB)  
How much the compressor works. Phones path only; grayed on Digital. With CMP on, expect more ALC (see ALC meter).

**AGC FAST RELEASE** (50-2000 ms)  
How quickly the AGC recovers after a strong signal, when AGC is FST. It has no effect in SLO (2,000 ms) or MED (1,000 ms).

### MODE

**LSB, USB, DIG-U, CW, AM, FM**  
Sets the mode of the active VFO. Each mode remembers its own filters.

- DIG-U is upper sideband for digital modes. It has its own filters (Hi down to 1.0k) and switches audio to Digital.
- FM is narrow FM.

### FM controls (shown only in FM)

**SIMPLEX**  
Lit: transmit on the receive frequency. Off: on the 10 m repeater outputs (29.610-29.700 MHz) you transmit 100 kHz lower, on VFO B, using split. Anywhere else, FM is always simplex.

**TONE**  
CTCSS tone sent with FM transmit, for repeaters that need one. TONE off = no tone.

**SQL**  
Lit: FM noise squelch on (audio muted when only noise is heard). Off: always open.

### NOISE

**NB**  
Noise blanker on and off.

**NR**  
Noise reduction on and off.

**AN**  
Automatic notch on and off. Removes steady tones (carriers).

**Pulse** (50-510)  
Noise blanker pulse width.

**Thr: LOW / MED / HIGH**  
Noise blanker threshold:

- LOW: blanks only big pulses (8× the band level).
- MED: 6× the band level, a good place to start.
- HIGH: blanks smaller pulses too (5× the band level).

**NR: LOW / MED / HIGH**  
Noise reduction level:

- LOW: about 7-8 dB less hiss, natural sound.
- MED: about 12 dB less hiss, a touch of warble.
- HIGH: about 16 dB less hiss, more warble. For weak signals in heavy noise.

### Transmit audio

**MON**  
Lets you hear your own transmit audio.

**TX BW**  
Transmit bandwidth. Each click steps 2.4 → 2.7 → 3.0 → 5.5 kHz.

### CW controls (shown only in CW)

**CW SPEED - / +**  
Keyer speed in words per minute.

**CW PITCH**  
Each click steps 400 → 600 → 700 → 800 Hz. This is the tone you hear and where CW signals sit in the filter. It's the same setting as on the CW tab.

### RIT

**RIT**  
Receive offset on VFO A only; you still transmit on the VFO frequency. Lit = on. The offset shows in red on VFO A. While VFO B is selected, RIT is off and these controls are greyed; going back to VFO A turns your RIT setting back on. In split, RIT moves only the VFO A receive frequency.

**Clear**  
Sets the offset to 0. RIT stays on or off as it was.

**Offset slider** (-500 to +500 Hz)  
Sets the receive offset. Point at the slider and turn the mouse wheel to move it 10 Hz per step.

### LOG

Opens the Debug Log window. To send the log files with a problem report, see "Zip MSCC log files" in Part 7.

---

## Part 2: CW tab

![The CW tab](images/cw-tab.png)

*The CW tab: keyer settings at the top, the four CQ memories below*

The CW tab sets up the radio's built-in keyer and its message memories. CW SPEED and CW PITCH also appear on the right rail in CW mode; both places change the same setting.

### CW CONTROLS

**Use external electronic keyer (legacy)**  
Check this if you use your own external keyer, or have a Legacy radio, which has no built-in keyer. The built-in keyer controls gray out; HOLD still works. If you are connected, MSCC asks first. OK: MSCC saves the change and reconnects by itself, which takes a few seconds; the Connect / Disconnect button is gray until it is done. Cancel: nothing changes. With the servers on another computer, restart them there and press Connect.

MSCC sets this box from the radio's firmware. The servers (ms-sdr 3.238 Windows, 3.234 Pi) read the firmware at start: a Legacy radio (Proficio, Geminus or Ultimus Legacy) always gets the external keyer; on a new install an MKII radio gets its built-in keyer once (`KEYER_AUTO=1` in `mscc.ini`), with no restart. The client then ticks or unticks this box to match. After that your own choice is kept, so an MKII owner with an external keyer can tick it. On a Pi, MSCC Init sets the keyer type (Automatic, MKII built-in keyer or External keyer).

**Key jack on a Legacy radio**  
A Legacy radio transmits in CW when either contact of the key jack, tip or ring, is connected to ground.

- Push the plug all the way in. A plug that is only partly in can short the ring to ground and hold the radio in transmit.
- Plug in or unplug the key with the radio off, or out of CW mode.
- Use a stereo (3-conductor) plug. Wire your key or keyer to the tip and the sleeve, and leave the ring unconnected. A mono plug grounds the ring, so the radio is keyed all the time.
- If the receiver goes quiet as soon as you select CW, or CW doesn't transmit as it should, check the plug and the cable first.

**KEYER MODE**

- STRAIGHT: a straight key, a bug, or an external keyer plugged into the key jack.
- IAMBIC-A and IAMBIC-B: paddles with squeeze keying. In mode B, letting go during a squeeze adds one more opposite element; mode A doesn't.

**SPACING**

- ELEMENT: the keyer spaces the dots and dashes; you time the gaps between letters.
- LETTER: the keyer also makes the gap between letters.

**PADDLE**  
NORMAL, or REVERSE to swap the dot and dash sides.

**WEIGHT**  
25, 50 or 75. 50 is standard. Lower makes the elements lighter (shorter), higher makes them heavier.

**PITCH**  
400, 600, 700 or 800 Hz: the tone you hear, and where CW signals sit in the filter.

**SPEED** (5-60 WPM)  
Keyer speed. Click - or + to change it by one.

**FARNSWORTH** (off, or 5-60 WPM)  
Letters are sent at SPEED, with longer gaps between them, as if sent at the Farnsworth speed. It applies to the CQ memories. Step below 5 to turn it off.

**PADDLE** (next to FARNSWORTH)  
Checked: Farnsworth spacing on the paddles too. You key at your own pace and the keyer sends at SPEED with Farnsworth gaps. If you get 20 letters ahead you hear STP and the paddles pause; when the keyer catches up you hear RES.

**HOLD** (50-2550 ms, steps of 50)  
How long the radio stays in transmit after the last key-up.

**AUTO** (next to HOLD)  
Checked: MSCC sets HOLD from SPEED and FARNSWORTH, so the radio stays in transmit between letters and drops to receive between words.

**POTENTIA / QSK**  
Check this when a Potentia 50/100 amplifier is attached. The amplifier and the radio's PA are keyed together, with no amplifier key delay, for full break-in (QSK).

### CQ MEMORY

Four message memories, each up to 48 characters. The counter at the right of each line (for example 31/48) shows how many are used.

**Message line**  
Type the message. Letters, numbers and punctuation are allowed. The text is kept by MSCC on this PC; it is not read back from the radio.

**R**  
Stores this line in the radio's keyer, where it stays after power-off. Do this after any change to the text.

**P**  
Sends the stored message once. Touch the paddle to stop it.

R and P are grayed while MSCC isn't connected.

![REPEAT, PAUSE and the prosigns](images/cw-tab-bottom.png)

*REPEAT, PAUSE and the prosign list, at the bottom of the tab*

**REPEAT**  
Checked: P sends the message over and over, receiving during the pause between sends. Tap the paddle to stop. Needs keyer firmware 20261126 or later.

**PAUSE** (1-30 seconds)  
The time between repeats.

**Prosigns**  
Type one of these characters in a message to send a prosign as one sign, with no gap inside:

- `=` sends BT
- `+` sends AR
- `*` sends SK
- `(` sends KN
- `&` sends AS

`*`, `(` and `&` need keyer firmware 20261126 or later.

---

## Part 3: RX/TX tab

![The RX/TX tab](images/rxtx-tab.png)

*The RX/TX tab*

Power levels, the filters the servers keep, and transmit options. Several of these are also on the right rail; both places change the same setting.

### POWER LEVELS

Each slider is 0-100% of your QRP CAL power (5 W) with AMP off. With AMP on, the AMP CAL table sets the drive.

**Tune Power**  
Carrier level for TUN.

**CW Power**  
Output in CW.

**SSB Power**  
Output in LSB, USB and DIG-U.

**AM Carrier**  
Carrier level in AM.

**FM Power**  
Output in FM, set apart from the AM carrier.

**RADE Cut**  
How far RADE voice goes out below the SSB Power setting, 0 to -10 dB (default -6 dB). Between 0 and about -5 dB the ALC limits the RADE peaks: the power hardly changes, and the other station can hear the signal as overdriven. At -6 dB or lower the ALC meter stays at zero and each dB of cut is one dB less power (SSB Power 100, -6 dB: about 68 W peak, 45 W average). Keep the ALC meter at zero on RADE. It only changes RADE, not SSB.

The cut is measured from SSB Power 100, so RADE mode (Remote on, Digital, RADE ticked, or RADE on this PC) sets SSB Power to 100 and remembers the old value; leaving RADE mode (RADE unticked, Phones, Digital, or Remote off) puts it back. Set the RADE level with RADE Cut, not SSB Power.

Moving the SSB Power slider while RADE mode is on does not change the RADE power. It sets the SSB power to use after RADE: the Debug Log says, for example, "SSB after RADE: 52% (RADE stays at 100)", and the slider goes back to 100 when you let go. When you leave RADE mode, SSB Power is set to that value.

The right rail's power slider shows whichever one of these fits the mode you're in.

### DEFAULT FILTERS

**LOW, HIGH, CW, TX**  
The filter settings the radio servers keep and start with. While you operate, the Lo, Hi and CW buttons on the left rail and TX BW on the right rail set the filters, remembered for each mode and band.

### TX OPTIONS

**TX BW**  
Transmit bandwidth: 2.4, 2.7, 3.0 or 5.5 kHz. Same as TX BW on the right rail.

### PROCESSING

**AGC**  
SLOW, MED or FAST. Same as the SLO / MED / FST button on the right rail. NB, NR, AN and AGC FAST RELEASE are on the right rail.

### Buttons

**QRP**  
Barefoot power: the same as AMP off. 100% is your QRP CAL level (5 W).

**AMP**  
Amplifier power: the same as AMP on. Uses the AMP CAL table and never drives above your QRP CAL level.

**Tune**  
The same as TUN on the right rail.

**2 TONE**  
Arms the two-tone test: 700 Hz and 1900 Hz together, for checking an amplifier's linearity. Once armed, TUN transmits the two tones in SSB (USB, unless you are already in USB or LSB). The level follows the SSB Power slider; at 100% the peaks reach the TUN level, each tone 6 dB down. Click 2 TONE again to disarm it.

---

## Part 4: FAVORITES tab

![The FAVORITES tab](images/favorites-tab.png)

*The FAVORITES tab, showing two 15 m favorites*

Favorites are named spots you can go back to, kept separately for each band. FT-8 on 20 m and FT-8 on 15 m are two different favorites. They are kept by MSCC on this PC (in MSCC_Favorites.ini), not in the radio or the servers.

Each favorite keeps the VFO, band, frequency, mode, low cut, high cut, CW filter and FM tone.

**Band**  
Shows the favorites of one band.

**Name**  
Type a name for a new favorite.

**SAVE**  
Saves what you are on now under the name, in the radio's current band.

**DELETE**  
Removes the selected favorite, from this band only.

**The list**  
Double-click a favorite, or select it and press Enter, to go back to it.

---

## Part 5: Calibration

Factory values for your radio model are loaded automatically, so calibration is a touch-up, not a must on day one. When you do it, go in this order:

1. FREQ CAL: frequency accuracy. Everything else depends on being on frequency.
2. RX IQ: receive image balance.
3. QRP CAL: output power on each band (dummy load and wattmeter).
4. TX IQ: transmit image balance (needs QRP CAL done).
5. AMP CAL: only if you use an amplifier (needs QRP CAL done).
6. Save settings (left rail): keeps a copy on the PC.

**While a calibration tab is open**

- SPLIT turns off, and A>B, B>A, A<>B and SPLIT are grayed.
- QRP CAL, TX IQ and AMP CAL stop any transmit as you enter and set Tune power to 100% for the calibration.
- When you leave the tab, MSCC puts back the frequency, mode, filters and power you had.

### QRP CAL (AMP must be off)

![The QRP CAL tab](images/qrp-cal-tab.png)

*The QRP CAL tab: every HF band calibrated (green)*

QRP CAL sets the radio's full output, 5 W, on each band. Everything else (the power sliders, AMP CAL) is a percentage of it. It is stored in the radio.

**Do not set more than 5 W.** More than 5 W causes spurious emissions on all current models.

**Steps**

1. Turn AMP off.
2. Connect a 50-ohm dummy load (5 W or more) through a wattmeter.
3. Open QRP CAL and click a band under BAND SELECTION. The radio tunes to that band's calibration frequency.
4. Click CALIBRATE. The radio transmits and the POWER slider comes alive. The first time, MSCC asks you to confirm that a dummy load or matched antenna is connected.
5. Move POWER until the wattmeter reads 5 W, not more.
6. Click CALIBRATE again. MSCC asks "SAVE THIS CALIBRATION?". Yes stores it in the radio and the band's lamp turns green. No goes back to the previous value.
7. Repeat for each band.

**CALIBRATION STATUS**  
One lamp per band: green = calibrated, white = not yet. Bands your radio can't use stay white.

**BAND SELECTION**  
Picks the band to calibrate.

**POWER**  
Sets the output. It works only while CALIBRATE is on.

**CALIBRATION STEP**  
The current setting, as the radio reports it.

**TX**  
Sends a test carrier, to check the power without changing anything.

**CALIBRATE**  
Starts calibration. Click again to save it (Yes) or go back to the previous value (No).

**RESET ALL**  
Puts the factory power table back on every band, in the radio and the files, after a warning. TX must be off.

### RX IQ (receive image balance)

![The RX IQ tab](images/rx-iq-tab.png)

*The RX IQ tab before START: the controls are grayed until a session is running*

An unbalanced receiver shows a weak mirror copy (image) of a strong signal 24 kHz away. RX IQ moves the image down into the noise. The value is stored in the radio, one per band.

**Steps**

1. On the MAIN tab choose an amateur band (on a Geminus, 2200 m or 630 m) and tune near a strong, steady signal. RX IQ doesn't work in general coverage (USER).
2. Open RX IQ and press START. Find the image on the spectrum, 24 kHz from the signal. UP 24 kHz shifts the receiver to help you find it.
3. Move I/Q OFFSET until the image drops into the noise. The best value is different for every radio and band.
4. Press SAVE and answer Yes to "SAVE THE CURRENT I/Q VALUE?". No keeps the old value.
5. Repeat for each band you use.

**BAND / FREQ**  
The band and frequency being balanced.

**START**  
Starts or ends the session. The other controls work only while it runs.

**UP 24 kHz**  
Shifts the receiver up 24 kHz, to help find the image.

**SAVE**  
Saves the value for this band in the radio, after asking.

**APPLY ALL**  
Copies the current value to every band, in the PC files only. Use SAVE on each band to store it in the radio.

**RESET ALL**  
Sets every band back to no correction, in the radio and the files, after a warning. TX must be off.

**I/Q OFFSET** (-200 to +200)  
Adjust for the weakest image.

**ZERO**  
Sets the offset to 0 and saves it.

**LO FINE (Hz)** (-1000 to +2009)  
Fine retuning during the session.

**RESET FREQ**  
Clears LO FINE.

### TX IQ (transmit image balance; AMP must be off)

![The TX IQ tab](images/tx-iq-tab.png)

*The TX IQ tab*

An unbalanced transmitter sends a weak image 24 kHz from your signal. MSCC can't hear its own transmit image, so you need a second receiver. Use a dummy load, and keep the second receiver's antenna well away so it doesn't overload. Do QRP CAL first. The values are stored in the radio, one pair per band.

**Steps**

1. Turn AMP off. Open TX IQ and pick a band. The radio tunes to that band's TX IQ frequency.
2. Tune the second receiver about 24 kHz from that frequency, to find the image.
3. Set POWER (default 100) and press TX.
4. Move OFFSET for the weakest image on the second receiver.
5. Step PHASE one click at a time for the weakest image, then recheck OFFSET. Go back and forth until neither improves it.
6. Press SAVE and answer Yes to "SAVE THE CURRENT I/Q VALUE?".
7. Press TX again to stop the carrier. Repeat for each band.

**BAND SELECTION**  
Tunes to the band's TX IQ frequency. Locked while TX is on.

**POWER** (0-100)  
Test carrier power.

**OFFSET** (-200 to +200)  
Amplitude balance. Works only while TX is on.

**PHASE** (-100 to +100)  
Phase balance in steps of 0.05 degree (±5 degrees). Set OFFSET first, then PHASE.

**TX**  
Starts or stops the test carrier.

**SAVE**  
Saves this band's values in the radio, after asking.

**RESET ALL**  
Writes the factory values into the radio and the files on every band, after a warning. TX must be off.

### AMP CAL (AMP must be on)

![The AMP CAL tab](images/amp-cal-tab.png)

*The AMP CAL tab*

AMP CAL sets the drive the radio uses when AMP is on, so your amplifier reaches its rated output without being overdriven. A band needs QRP CAL (green lamp on QRP CAL) first; otherwise MSCC shows "QRP / TRANSCEIVER HAS NOT BEEN CALIBRATED FOR THIS BAND".

**Where it is kept:** in the radio, with the firmware that comes with this release (Black Pill: 3.24 or later). The value then goes with the radio to any PC or Raspberry Pi, and the radio's value is used instead of the one on the computer. With other firmware it is kept only on the computer that runs the servers: do AMP CAL again if you move the radio to another one.

A band that isn't calibrated gives almost no power with AMP on. That protects the amplifier.

**Steps**

1. Put the amplifier in line, with a dummy load and wattmeter on its output. Turn AMP on.
2. Open AMP CAL, pick a band and click CALIBRATE. This transmits.
3. Move POWER up slowly until the amplifier just reaches its rated output. Not more.
4. Click CALIBRATE again and accept.
5. Wait 10 seconds, so the radio can store the value. Then do the next band.
6. When all bands are done, press Save settings on the left rail.

With a different amplifier, do AMP CAL again.

**CALIBRATION STATUS**  
One lamp per band: green = calibrated, white = not yet.

**BAND SELECTION**  
Picks the band to calibrate.

**POWER** (-99 to 0)  
Amplifier drive. 0 is the full QRP CAL drive; lower numbers drive less, and -99 means not calibrated. It works only while CALIBRATE is on. The box beside it shows the number, and STEP shows the setting the radio uses.

**TX**  
Sends a tune carrier through the amplifier path, to check the output without changing anything.

**CALIBRATE**  
Starts calibration. Click again to accept it.

**RESET ALL**  
Clears the amplifier calibration on every band, after a warning. Until you redo AMP CAL, those bands count as not calibrated and give almost no power with AMP on.

### FREQ CAL (frequency calibration)

![The FREQ CAL tab](images/freq-cal-tab.png)

*The FREQ CAL tab after a CHECK. The tab switched the radio to CW and zoomed the spectrum*

FREQ CAL corrects the radio's frequency against a steady carrier of known frequency: a time station such as WWV or RWM on HF, or 198, 660 or 880 kHz on a Geminus. Use the USER band button to get there. Any other carrier works too, for example a local AM station or a signal generator, if you know its exact frequency.

Broadcast stations can be a few Hz off. On a Geminus, run CHECK on two or three stations: when they ask for about the same change, the value can be trusted.

Opening FREQ CAL switches the radio to CW with a 600 Hz pitch and the 200 Hz filter, which the measurement needs. When you leave the tab, your mode, filter and pitch come back. If the mode shows anything but CW, press CW before AUTO or CHECK.

**Steps**

1. Click USER on the band bar until you reach a strong time station, for example WWV 10.000 MHz.
2. Open FREQ CAL.
3. Click AUTO. The measurement takes about 5 seconds.
4. MSCC shows how far off the radio is, the correction in use and the new one. Click Yes to store the new correction in the radio, or No to leave it as it is. If it is right already, MSCC says ALREADY CORRECT and does not ask.
5. Click CHECK to confirm. An error of about 1 Hz or less is normal, because the radio corrects in whole Hz.

Stay on the tab until each run finishes. While a run is going, MSCC won't open QRP CAL, AMP CAL or TX IQ.

**AUTO**  
Measures the carrier you're tuned to and asks before it stores anything. If you're not on WWV, RWM, 198, 660 or 880 kHz, MSCC first asks if there is a carrier exactly on that frequency. If the signal is too weak or isn't a steady carrier, MSCC says so and stores nothing.

**MANUAL**  
Adjust by ear: the carrier is heard as a 600 Hz tone. Use - / + to change the correction: 0.05 ppm per click, or 1 ppm with Ctrl + click. Then click MANUAL again; MSCC asks "ACCEPT THIS MANUAL CALIBRATION SETTING?". The radio stores the new correction only when you answer Yes. You can't leave the tab while MANUAL is on.

**CHECK**  
Measures the error without changing anything. It shows the error in Hz, the correction in use and how far the signal is above the noise.

**RESET**  
Returns to the factory calibration, after asking. Run AUTO next: until then, CHECK first tells you that the calibration was reset. Click OK to run CHECK anyway.

**STOP**  
Ends an AUTO or CHECK run. The calibration is not changed.

With older servers a run still takes about 70 seconds, and AUTO needs two runs.

**MANUAL ppm** is the change you make in MANUAL. **RESULT:** shows how the run is going and how it ended, with the correction in use in ppm:

| RESULT | Meaning |
| --- | --- |
| MEASURING, CHECKING | AUTO or CHECK is running. Wait about 5 seconds. |
| STORING | You answered Yes; the new correction is going to the radio. |
| AUTO COMPLETED | The new correction is stored. Run CHECK to confirm. |
| CHECK COMPLETED | The error in Hz. Nothing was changed. |
| ALREADY CORRECT | AUTO found nothing to correct. |
| NOT CHANGED | You answered No. The radio keeps its old correction. |
| AUTO FAILED, CHECK FAILED | It did not work; the reason follows. |
| NOT STORED | The radio did not take the MANUAL or RESET value. Try again. |
| MANUAL CALIBRATED | You accepted the MANUAL setting; it is stored. |
| NOT CALIBRATED | You did not accept the MANUAL setting. |
| RESET | The factory calibration is back. Run AUTO. |
| STOPPED | You clicked STOP. Nothing was changed. |

---

## Part 6: SETTINGS tab

The SETTINGS tab scrolls; it is shown here in three parts.

![SETTINGS: skins and appearance](images/settings-1.png)

*SETTINGS, top: SKINS and UI Appearance*

### USER MANUAL

**USER MANUAL** (top right; MSCC 12.30.2 or newer)  
Opens this manual in your PDF program. The **F1** key does the same in the main window. The installer puts the manual that belongs to your MSCC version on the PC. If the file is missing, the newest manual on the internet opens instead.

The manual is also in the Windows Start menu: **MSCC-NET9**, then **MSCC User Manual**.

### SKINS

**Off, Steel, Classic, Dark, Olive and your own skins**  
A skin sets all the colors at once. Off uses the colors chosen under UI Appearance. BACKLIGHT and TINT stay as you set them whatever the skin.

**Create Skin...**  
Makes your own skin from three colors: the face, the text and the buttons.

**Export...**  
Saves the selected skin to a .skin file. MSCC Avalonia can open it too.

**Import...**  
Adds a skin from a .skin file, made here or in MSCC Avalonia.

**Delete**  
Deletes the selected skin you made. The built-in skins can't be deleted.

### UI Appearance

Changes show at once.

**UI BACKGROUND**  
Window background color, or CUSTOM, which opens a color chart (click CUSTOM again to change it).

**UI PANEL**  
Panel color. AUTO is a little lighter than the background. A CUSTOM background sets this to AUTO.

**UI BUTTON**  
Button color.

**UI ACCENT**  
Color of the headings and readouts. AUTO follows the background.

The color swatch and code under each list show the color in use.

**Reset defaults**  
Back to the standard colors: background black, panel AUTO, buttons yellow, accent AUTO.

**BACKLIGHT**  
Brightness of the lit VFO and meter faces. 100% is full.

**TINT**  
The color of the lit VFO and meter faces.

![SETTINGS: audio](images/settings-2.png)

*SETTINGS, middle: Audio*

### Audio

Disconnect and Connect after any change here.

**Operator (phones) Out**  
Your speaker or headphones. This is the only device Connect needs.

**Operator (phones) Mic**  
Your microphone, for voice transmit. Optional.

**Digital Out**  
Audio out to your digital program, for example CABLE Input (VB-Audio). Needed for digital modes.

**Digital Mic**  
Audio in from your digital program, for example CABLE Output. Needed to transmit in DIG-U.

**Refresh**  
Looks for audio devices again, for example after plugging in a headset.

**Apply**  
Saves your choices. Changing a list also saves.

Each choice is saved by the device's full name as listed (Windows cuts it at 31 characters), so two devices that both start with "Speakers" can't be mixed up. Older MSCC saved only the first word; at start MSCC replaces it with the full name when it fits one device. If it fits more than one, the top line says "Setup needed: ... more than one 'Speakers' device": pick yours here, then Disconnect and Connect. Renaming a device in Windows (Control Panel → Sound → Properties) also works; choose it here again afterwards.

A saved device that is unplugged stays in the list as "(not connected)". With the servers on this PC you can unplug a headset while MSCC runs: the spectrum goes on, and the headset's sound and mic come back a few seconds after you plug it in again (not during a transmission).

The radio's own USB sound device is not offered in these lists. It must never be used as a speaker or mic.

**VOX** (bottom of the Audio section)

VOX keys the transmitter when you talk and goes back to receive when you stop. The servers listen to the mic they transmit from: the Phones mic, or this PC's mic in Remote Phones. It works in USB, LSB, AM and FM, and in RADE (see VOX in RADE below). It does nothing in CW, plain Digital, TUNE or 2 TONE. Use headphones: received audio from a speaker can key it. VOX changes work at once, no Disconnect needed. Needs release R12-13-0 or newer (Windows ms-sdr 3.237 and trans 3.181; Pi ms-sdr 3.233 and trans 3.170).

**VOX button**  
Lit = VOX on. The line next to it says what VOX is doing: ready, transmitting, or why it is idle. VOX is turned off at the servers when the client disconnects.

**Mic level**  
Your mic level at the servers, in dB, while VOX is on. Local Phones: before Mic Gain. Remote Phones: after the Remote window's mic level. Watch it while you talk to see where your voice sits.

**Threshold**  
The mic level that keys the transmitter, -60 to 0 dB (default -30). Set it a little under your speaking level and above the room noise. Lower = more sensitive.

**Hang time**  
How long you can pause before VOX goes back to receive, 200 to 2000 ms (default 500).

**PTT and VOX**  
While VOX transmits, the PTT button is lit. VOX only unkeys what it keyed: if you key with PTT, the foot switch or CAT, VOX never drops you. If you press PTT while VOX is transmitting, transmit stays on until you press PTT again. The servers delay the mic by 50 ms while VOX is on, so the first word is not cut.

**VOX in RADE** (release R12-13-0 or newer)  
In RADE the servers only see the RADE signal, so VOX runs in the client instead: it listens to your mic going into the RADE encoder (after Mic vol) and uses the same VOX button, threshold and hang time. The Mic level bar then shows the client's own mic. VOX keys PTT when you talk; after the hang time it sends the RADE end of over and unkeys, so the other station's decoder drops cleanly. Each VOX drop ends the over, so set the hang time to about 1 to 1.5 s to keep talking through short pauses. The other station's decoder needs a moment to sync at the start of each over, so the first syllable may be lost. PTT works as above: pressing it during a VOX over keeps you on the air until you press it again.

### Transmit time limit

**Slider, 0 to 30 minutes**  
The radio goes back to receive after this time in transmit without a break, whatever keyed it: PTT, TUN, VOX, foot switch or a CAT program. A message says so. It starts at 10 minutes; all the way left = off. It doesn't apply to CW sent with a key or the keyer. Needs ms-sdr 3.240 or newer.

![SETTINGS: COM port, temperatures and reset](images/settings-3.png)

*SETTINGS, bottom: COM Port, Radio temperatures and Configuration*

### COM Port

Optional. Disconnect and Connect after a change.

**Port**  
The serial port the servers use for CAT and keyer hardware. Leave it blank if you don't use CAT.

**Refresh**  
Looks for serial ports again.

**Apply**  
Saves the port.

**Baud**  
Default 9600.

**PTT via serial pin (PIN=1)**  
Lets a program key the radio with the serial port's RTS line.

### Radio temperatures

**Transceiver temperature**  
Labeled with the radio's name, for example "Proficio: 33.0 °C".

**Heat sink**  
The heat sink temperature, on radios with a Black Pill. OPEN or SHORTED means a thermistor fault: open or unplugged, or shorted.

**Amplifier temperature and current**  
Reserved for a future amplifier.

### Configuration

**Reset configuration to defaults...**  
Resets MSCC's settings on this PC (screen, audio, COM port, colors) and closes MSCC; start it again afterwards. A last resort. These are kept: favorites, band stacks and the last frequency of each band, your own skins, remote audio setups, all calibration (TX IQ, RX IQ, QRP power, frequency and amplifier, and the Save settings copies), recordings and logs. To reset calibration, use the RESET or RESET ALL button on its own tab.

---

## Part 7: Other windows

These windows open from buttons in the main window. Each can stay open while you operate.

### Spectrum / Waterfall Controls (S/W)

![The S/W window, top](images/sw-window.png)

*The S/W window, top: the spectrum settings*

Opened and closed with S/W on the right rail. The window scrolls. Changes show at once and are saved.

**Spectrum**

**FILL, BACKGROUND, CURSOR, LINE**  
Colors of the spectrum: the fill under the trace, the background, the VFO cursor and the trace line. SCOPE means no fill: just the trace line, like an oscilloscope. CUSTOM (background) opens a color chart.

**BASELINE** (0-100, < and > step one)  
Raises or lowers the noise floor on the display. 50 is neutral. MSCC keeps one setting per band.

**AUTO** (beside BASELINE, starts off)  
Keeps the noise floor at the same height on every band. The first time you tick it, the noise floor stays where it is on the screen. BASELINE then sets that height for all bands. The dB scale moves with it, so the levels stay right. It settles about a second after a band change and holds still while you transmit. GRID MIN is not used while AUTO is on. The waterfall does not change.

**dB CAL** (-20 to +20, RST = 0)  
Trims the level the spectrum shows, so a known signal reads right. 0 is the factory setting; − lowers the display, + raises it.

**GRID MAX / MIN** (RST = −20 / −155)  
The top and bottom of the spectrum in dBm. Lower GRID MAX to see weak signals bigger.

**SMOOTHING** (0-30)  
Averages the spectrum and waterfall over time: higher is steadier but slower. 0 is a light average.

**AUTO SNAP** and **1 kHz / 500 Hz / 100 Hz**  
When ticked, clicking the spectrum rounds the frequency to the step chosen beside it. Not used in CW.

**VIEW GRID**  
Horizontal dB lines on the spectrum.

**dB LABELS**  
dB numbers down the left side.

**PEAK MARKER**  
Right-click a signal on the spectrum to mark it and show its frequency and level. Right-click the marker to remove it. Left-click still tunes.

**TIME DISPLAY**  
Local, UTC and WWV time above the spectrum (see Clocks in Part 1).

![The S/W window, bottom](images/sw-window-2.png)

*The S/W window, bottom: the waterfall settings*

**Waterfall**

**PALETTE COLOR**  
Red/Yellow, Enhanced, Spectran or BlackWhite.

**WF HIGH (hot)** (−100 to −20)  
The level shown in the hottest color. Lower it for more contrast on weak signals.

**WF LOW (cold)** (−160 to −90)  
The level shown as background. Raise it a little if the background looks milky.

**RST**  
Back to the standard range: HF −40 / −115, LF −35 / −105.

**GAIN (fine)** and **ZERO (fine)**  
Fine trims. Set WF HIGH and LOW first; Gain 50 and Zero 0 are neutral.

**TIME MARKER** (0-5)  
Click to step 0 → 1 → … → 5. Draws a white time line across the waterfall every so many seconds (labeled in UTC); 0 is off.

**Climbing**  
Ticked: new lines appear at the bottom and move up. Unticked (normal): new lines at the top, moving down.

**SPECTRUM SIZE** (20-80%)  
How much of the display height the spectrum gets; the waterfall gets the rest.

**SAVE TO SKIN**  
Saves the spectrum colors and the waterfall palette into the skin that is on. Grayed when skins are Off.

**Close**  
Closes the window (the same as S/W again).

### Debug Log

![The Debug Log window](images/debug-log-window.png)

*The Debug Log window*

Opened with LOG on the right rail. A running list of what MSCC is doing: connections, button presses, audio statistics and errors. It's also written to a file in MSCC's logs folder. Useful when reporting a problem.

**RESET LOGS**  
Clears the list and starts a new log file.

**Pause**  
Stops the list scrolling so you can read it. The file keeps logging.

**EXIT**  
Closes the window.

### Zip MSCC log files

Puts all the log files, from MSCC and from the servers on this PC, in one zip file to send with a problem report. It is a separate program, and works with MSCC open or closed.

1. In the Windows Start menu, open **MSCC-NET9** and click **Zip MSCC log files**. Or double-click `zip-mscc-logs.cmd` in `C:\mscc-net9`.
2. A message says where the zip is: on your desktop, named `MSCC-logs-` with the date and time. Click **OK**.
3. Attach the zip to your report on the [Multus forum](https://multussdr.groups.io/g/main/topics).

In the zip, private details are replaced: your Windows user name, computer names, network addresses, e-mail addresses, your own callsign and grid (as set in the FreeDV Reporter window) and your CQ memory texts. The log files on your PC are not changed. Other stations' callsigns and the names of your sound devices stay in, so look through the zip before you post it if that matters to you. Needs release R12-30-2 or newer.

Do it soon after the problem, before you restart MSCC. If the radio is on another computer, the zip has only this PC's logs. The server logs are on the radio's computer: if that is a Windows PC, run Zip MSCC log files there too.

### Remote Audio

![The Remote Audio window in Digital with RADE V1 voice](images/remote-audio-window.png)

*Picture from before version 1.1.0: the buttons look different now, see the newer pictures under RADE voice below. The Remote Audio window in Digital with RADE voice on, set to V1 (title "Remote Digital - RADE V1"): in sync at 14 dB, KG5RF's callsign decoded, and the sync counters below. REPORTER is green because the FreeDV Reporter list is open*

Opened with Remote on the left rail, when this PC operates a radio connected to another computer. The radio's audio comes over the network to this PC, and your microphone (or digital program) goes back. The title shows Remote Phones or Remote Digital.

A button with a lit bar is on. Click it again to turn it off.

**Phones / Digital**  
Phones: your headphones and mic on this PC. Digital: WSJT-X, fldigi and so on, on this PC through the virtual audio cable; MSCC provides the TS-2000 CAT. The lines below the heading show how to set up the digital program and which COM port the CAT is on.

**RADE** and **V1 / V2** (shown in Digital)  
FreeDV's RADE digital voice, done inside MSCC: no FreeDV program needed. Click RADE to talk RADE with your headset; click it again to go back to plain Digital. The box beside it picks the RADE version, V1 or V2. See RADE voice below.

**REPORTER**  
Opens the FreeDV Reporter station list; press again to close it. Lit while the list is open. MSCC remembers it: if the list is open when you close MSCC, it starts again by itself the next time RADE voice is running. If you closed it, it stays closed. See FreeDV Reporter below.

**PTT** (right of REPORTER, RADE only)  
The same as PTT on the main window: click to turn it on, click again to turn it off. Red while transmitting, orange while the end of over goes out.

**RADE status panel** (while RADE is on)  
SYNC in green, with the SNR and how far off frequency, while a RADE signal is decoded. Without sync it says NO SYNC, and which way to move the dial when a signal is there but too far off. While you transmit it says TRANSMIT in red, then END OF OVER in orange. Under that, **Last heard** shows the last callsign decoded from another station, the time and the SNR, for example "Last heard: W6GOK 17:28 SNR 13 dB". It stays until a new call is heard, also after RADE off/on, a V1/V2 change or a restart.

**Sync counters** (the small line under Last heard)  
How receive has gone since RADE was turned on: **Syncs** = how many times a signal came into sync for 1 second or more (shorter false locks are counted in brackets as "short"), **longest** = the longest unbroken sync, **now** = the current sync (only while in sync), **total** = all the time in sync. Click the line to set the counters back to 0.

**MIC line and bar** (RADE, under the sync counters)  
While you transmit: "MIC: peak 0.40 (-8 dB)" and a bar showing how loud your voice goes into the RADE encoder. The first number is on FreeDV's 0 to 1 scale, the second in dB. The bar runs from -40 dB on the left to 0 dB on the right; the grey mark is 0.4 (-8 dB), where your loudest words should reach, the level FreeDV recommends. Green is good, amber now and then is fine, red (and "MIC: Clipping" with a number) means too loud. The number is how many tiny slices of your voice were cut off (48,000 per second), so a few dozen means only the loudest peaks clipped. The line says "MIC: -" when you are not transmitting.

**Setup** with **SAVE**, **SAVE AS**, **DELETE**  
A setup remembers Phones or Digital, the devices, volumes, mute and EQ. Pick one from the list to change them all at once. SAVE stores the current settings in the selected setup, SAVE AS as a new one, DELETE removes it. Moving the volume or EQ sliders also updates the setup in use, so the levels you set come back when you return to it.

**RECEIVE: Device and Volume**  
Where the radio's audio plays on this PC, and how loud.

**MUTE**  
Silences the audio here without stopping it.

**RECORD** (beside MUTE, RADE only)  
Saves each RADE over you receive. Off when you start; MSCC remembers your choice. The line under the buttons shows what it is doing: "Ready", "Recording 0:23", or "Saved" with the length and the callsign. If a file cannot be written it turns amber and says "Not saved" and why. **OPEN FOLDER** beside it opens the folder with the recordings. See Recording under RADE voice below.

**MONITOR AT RADIO**  
Keeps the speaker at the radio's computer playing while you operate remotely. Off by default.

**EQ (RECEIVE): Low, Mid, High** (±12 dB, the number at the right)  
Tone control for the received audio, in Phones and in RADE (the decoded voice). RADE keeps its own EQ settings, so changing them does not change Phones. High lifts the treble from about 5 kHz. Not shown in plain Digital, so your digital program gets the audio unchanged. **Reset RX EQ** (top right of the RECEIVE box) sets all three to 0 and turns EQ off.

**TRANSMIT: Mic and Mic vol**  
The microphone (or, in Digital, the cable output from your program) sent to the radio, and its level. In Remote Phones, Mic vol is your mic level: the main window's Phones Mic Gain is greyed and held at 100.

**EQ (TRANSMIT): Low, Mid, High** (±12 dB, RADE only)  
Tone control for your voice going into the RADE encoder, under Mic vol. Low acts below about 300 Hz, Mid around 2 kHz, High from about 5 kHz. Off and at 0 when you start. A boost raises your mic peaks: watch the MIC bar and turn Mic vol down if needed. **Reset TX EQ** (top right of the TRANSMIT box) sets all three to 0 and turns EQ off; AGC and Mic vol stay as they are. RADE setups save it.

**AGC** (beside EQ under TRANSMIT, RADE only)  
Keeps your voice at a steady level into the RADE encoder. Off when you start. See "AGC" under RADE voice in Part 7. RADE setups save it.

**RECORD** (beside AGC, RADE only)  
Saves each RADE over you send. On when you start; MSCC remembers your choice. **OPEN FOLDER** beside it opens the folder with the recordings. See Recording under RADE voice below.

**Statistics box**  
A running count of audio packets. drops, underruns and late should stay at or near 0; if they climb, the network is struggling.

**Status line**  
RX and TX on or off, and the audio buffer (in ms).

### RADE voice (V1 and V2)

RADE is FreeDV's newest digital voice. MSCC turns your voice into the RADE signal on this PC and decodes the RADE signal it receives back into speech, so you need only a headset. It does both versions:

- **V1**: what most FreeDV stations send today (FreeDV 2.x, mode RADEV1 on FreeDV Reporter).
- **V2**: FreeDV 3.0 and later (mode RADEV2).

V1 and V2 cannot hear each other, and neither works with the older FreeDV modes (700D, 1600 and so on). Pick the version the other station uses: FreeDV Reporter's Mode column shows it.

1. Open Remote on the left rail and pick **Digital**.
2. Click **RADE** so it lights, and pick **V1** or **V2** in the box beside it. The first time, choose your headset in the RX **Device** and your mic in **Mic**. RADE keeps its own devices and setups, apart from plain Digital (your WSJT-X cable settings stay as they are). Tip: save them as a setup named RADE.
3. Put the radio in **USB** (DIGU) on a FreeDV frequency, for example 14.236 MHz.
4. Talk with PTT (the button, the foot switch or the radio's PTT).

You can change between V1 and V2 while RADE is on; MSCC restarts RADE in the new version. The choice is remembered, and setups save it too.

**Receiving.** The phones stay quiet until a RADE signal is in sync. The status line shows SYNC, the SNR and the offset; the line under it counts the syncs (see Sync counters above). The receiver only pulls about ±30 Hz: if the status line says "move the dial UP" or "DOWN", tune a little that way. Below about 5 dB SNR, sync comes and goes and little speech gets through.

**Transmitting.** **Mic vol** sets how loud your voice goes into the RADE encoder. The RADE signal itself always goes out at the same level, so the ALC meter stays at 0 and the SSB power slider sets the power out. VOX works in RADE too (Part 6, Audio, VOX in RADE).

![The RADE window while transmitting RADE V2](images/remote-audio-rade-tx.png)

*Transmitting RADE V2: PTT is red, and the MIC bar is green and reaches the grey mark, a good level. Under RECEIVE, EQ is on for the decoded voice*

**Setting your mic level.** Key up and talk in your normal voice, watching the MIC bar. Your loudest words should reach the grey mark near the right end. Green is good. Amber now and then is fine. If the bar turns red or the line says "Clipping", turn Mic vol down. If the bar never gets near the grey mark, turn Mic vol up. If Mic vol is already at 100, raise the microphone level in Windows Sound settings, under Recording. A level that is far too low makes RADE sound rough or raspy at the other end. So does background noise such as a fan or an air cleaner, because RADE sends it along with your voice.

**Transmit EQ.** The **EQ** button under Mic vol, to shape your voice before the encoder, for example less Low for a boomy mic or a little High or Mid for more clarity. Ask the other station how it sounds, and listen to your recordings.

**AGC.** Turn on **AGC**, beside EQ under TRANSMIT, to keep your voice at a steady level into the encoder. It slowly turns your voice up or down, by up to 12 dB, over a few seconds, and holds still while you pause. It also holds back sudden loud peaks. It remembers its setting for the next over and the next start. It is the same method FreeDV 3.0 uses.

Set Mic vol first, as above: the MIC bar shows your voice before the AGC, and the AGC cannot repair a mic that is already clipping. A very quiet voice counts as a pause and is not turned up. AGC changes only the voice, not your transmit power.

**Recording.** The RADE window has two RECORD buttons, one for what you receive and one for what you send. Each works on its own.

- **Received overs:** turn on **RECORD** beside MUTE. MSCC then saves every RADE over it decodes, as two files: `-voice.wav` is the decoded speech, the one to listen to. `-signal.wav` is the RADE signal as it came from the radio, from 5 seconds before sync; it sounds like noise, but it can be decoded again later. The file name has the date, the time, V1 or V2, and the callsign if one was decoded. An over with less than 1 second of sync is not saved, and a recording stops after 5 minutes. The newest 20 overs are kept, in the folder `rade-rx`. **OPEN FOLDER** under RECEIVE opens it.
- **Overs you send:** **RECORD** beside AGC. MSCC saves your voice as the RADE encoder heard it, after the transmit EQ and AGC. The newest 10 are kept, in the folder `rade-tx`. **OPEN FOLDER** under TRANSMIT opens it, so you can listen to yourself. Turn RECORD off if you don't want these recordings.

Both folders are under `%LOCALAPPDATA%\MSCC-NET9`. Older recordings are deleted by themselves, so copy the ones you want to keep to another folder.

**End of over.** When you release PTT, MSCC sends a short end-of-over signal before the radio unkeys, so the other station drops sync at once. PTT is orange for that half second; click PTT again in that time to stay on the air. The radio's foot switch does the same, with the Pi servers and with the Windows servers (ms-sdr 3.233 or later): press it again in that half second to stay on the air.

### RADE on this PC (servers local)

![The RADE window with the servers on this PC](images/rade-local-window.png)

*The RADE window with the servers on this PC (title "RADE V2"), in sync and recording the over it receives: no PHONES / DIGITAL choice, no RADE button and no MONITOR AT RADIO. The line under RECEIVE says CAT stays on the servers' COM port*

When the radio is connected to this PC and MSCC starts the servers (Launch Servers checked, or Host 127.0.0.1), RADE runs on this PC too: no second computer is needed. The left rail's Remote button then says **RADE**.

1. Press **Connect**.
2. Press **RADE** on the left rail. RADE voice turns on and the RADE window opens. Its title is "RADE V1" or "RADE V2".
3. The first time, choose your headset in the RX **Device** and your mic in **Mic**, and pick **V1** or **V2**.
4. Put the radio in **USB** on a FreeDV frequency and talk with PTT or the foot switch.

The RADE window is the Remote Audio window with only what RADE needs. PHONES / DIGITAL, the RADE button and MONITOR AT RADIO are hidden. Everything in RADE voice above works the same: receiving, the MIC bar, RADE Cut, end of over, callsign, REPORTER and the recordings.

**CAT.** The CAT COM port stays with the servers, as without RADE. Tune and key in MSCC, or with a program on the servers' COM port.

**Leaving RADE.** Click Phones or Digital, or close the RADE window with its X. SSB Power goes back to your value.

**Starting MSCC in RADE.** If RADE was on when you closed MSCC, it turns on again by itself after Connect. To start without RADE next time, leave RADE before you close MSCC.

**Callsign.** RADE sends your callsign as FreeDV does, so other stations see you in FreeDV Reporter's "heard" column. MSCC takes it from the **Callsign** box in the FreeDV Reporter window, so type it there once, even if you don't tick REPORT. In the same way MSCC decodes the other station's callsign: the Last heard line shows the call, and the Debug Log (LOG) and the main window's message line say so too. The two versions send it differently:

- **V1** sends it in the end-of-over burst (up to 8 letters and numbers), so it arrives once, when the other station unkeys, even after a short over. A burst hit by fading is lost for that over.
- **V2** sends it all through the over, about 4.5 seconds for a call of up to 8 characters (up to 32, with /, for example VE3/W4MMP/M; longer calls take longer). The other station needs about 5 seconds of steady reception to decode it, so an over shorter than that carries no callsign. Because the call repeats, it decodes on weak signals too.

Some stations send no callsign (their program doesn't, or none is set). You then hear the voice, and the Last heard line keeps the station before, with its time. After each received over the Debug Log has a line that shows this: seconds in sync, sync drops, the longest part without a drop, SNR, and the call or "no call".

### FreeDV Reporter

![The FreeDV Reporter window](images/freedv-reporter-window.png)

*The FreeDV Reporter window on 20 m, reporting; the red row is a station transmitting*

Opened and closed with **REPORTER** in the Remote Audio window. A live list of FreeDV stations from qso.freedv.org (the FreeDV Reporter website), updated as they change.

**Callsign, Grid, REPORT my station**  
Type your callsign and grid square (for example FM19) and tick REPORT to show your own station on FreeDV Reporter. It is sent only while RADE voice is on: your frequency, transmit on and off (as mode RADEV1 or RADEV2, the version you picked) and, every 10 seconds while a RADE signal is in sync, the SNR you hear. With RADE off nothing is sent. When MSCC decodes the other station's callsign, it reports that call with the SNR, so the station sees you heard it. With V2 the call stays in your reports until that station stops; before the first decode of an over the report has a blank callsign. The Callsign box is also the callsign RADE sends on the air.

**Message**  
A short text about yourself that every station sees in the Msg column, for example your name, town or antenna. Type it and press Enter or **SEND**; nothing goes out while you type. **CLEAR** removes it. It is sent only while you report (REPORT ticked and RADE on). MSCC remembers the message and sends it again each time you connect.

**This band only**  
Ticked (the default): only stations on the band you are on; the list follows your band changes. Untick it to see every station.

**Status line**  
Connected (reporting or viewing only), the band and how many stations are shown. It also says when REPORT is waiting for a callsign, a grid or RADE.

**The list**  
Callsign, Locator, frequency (MHz), Mode, Last TX (local time), who they last heard and with what SNR ("?" = no callsign decoded), Updated (local time), Msg (the station's own message; point at a long one to read all of it) and the program they run. Sorted by frequency; click a column heading to sort by it, again to reverse. MSCC remembers the sort the next time the window opens. **Stations transmitting right now are red.** Your own station (the call in the Callsign box) is dark gold with bold white text.

**Double-click a station** to tune your radio to its frequency.

**Right-click a station** to open its QRZ.com page in your web browser. The radio does not tune. QRZ shows all of the station's details only when you are logged in there.

The window follows RADE. When RADE voice turns off, the window closes; when RADE turns on again, it comes back. If you close it yourself (REPORTER or its X), it stays closed until you press REPORTER again.

The list needs the internet; the window keeps a connection to qso.freedv.org only while it is open or while you report.

### Tuning Knob

![The Tuning Knob window](images/knob-window.png)

*The Tuning Knob window*

Opened and closed with KNOB by the VFOs. It shows the active VFO's frequency.

- **Drag** round the knob with the left mouse button: about 100 steps a turn. A fast spin multiplies the steps.
- **Mouse wheel** over the knob: one step per click; hold **Ctrl** for 10 steps.
- Each step is the STEP shown at the bottom (set with the STEP button in the main window). The first step from an odd frequency rounds it to the step, as the spectrum wheel does.

### Create Skin

![The Create Skin window](images/create-skin-window.png)

*The Create Skin window*

Opened with Create Skin… on SETTINGS. Makes your own skin from three colors.

**EDIT: Skin, Text, Buttons**  
Pick which color you are setting: the faceplate, all the writing, or the buttons.

**1. Hue, 2. Saturation, 3. Brightness**  
Set the color in that order: the shade, how strong it is, how light. Type a number or drag the bar.

**HEX**  
The color as a code, for example #3E4A58. You can type one in.

**Text contrast**  
How readable the text is on the faceplate. 4.5:1 or better is recommended; a lower value is shown as a warning, but you can still save.

**SAMPLE**  
Shows the colors as you change them.

**Name** and **Save As**  
Saves the skin under the name, adds it to the SKINS list on SETTINGS and turns it on.

**Apply**  
Tries the colors on the main window without saving.

**Close**  
Closes the window. If you used Apply but didn't save, the skin you had comes back.

### Custom color

Choosing CUSTOM in a color list (SETTINGS, or BACKGROUND in the S/W window) opens a small color chart.

**R, G, B** (0-255)  
Red, green and blue sliders.

**Hex**  
The color as a code; you can type one in.

**LINK**  
For grays: while lit, R, G and B move together.

**OK / Cancel**  
Use the color, or keep the old one.

---

## Part 8: Setup and help

### Installing

You need a Windows PC with a free USB port, the radio's USB cable, and a speaker or headphones. A microphone is only needed for voice. A mouse with a wheel makes tuning much easier.

1. Install Microsoft's **.NET Desktop Runtime 9**, both the x64 and the x86 version, from <https://dotnet.microsoft.com/en-us/download/dotnet/9.0>. Once per PC.
2. Download the newest `mscc-net9-R...-install.exe` from the [Releases page](https://github.com/w4mmp-ron/mscc-station/releases) and run it. It installs MSCC and the servers in `C:\mscc-net9` and puts **MSCC-NET9** on the desktop.
3. If Windows says "Windows protected your PC", click **More info**, then **Run anyway**.

To upgrade, close MSCC and run the newer installer over the old version. Your settings and calibration are kept. More details are in the [Windows install guide](https://github.com/w4mmp-ron/mscc-station/blob/main/installers/windows/INSTALL.md).

The numbers tell you how new a version is: R12-29-9 is December 29, build 9. The title bar shows the same number as 12.29.9.

### USB driver

Most radios need nothing: with the `-WinUSB` radio firmware, or Black Pill firmware 3.17 or newer, Windows installs its own driver when you plug the radio in.

You need the Zadig driver, once per PC, only if the radio has older firmware or the `-Zadig` firmware (for programs such as HDSDR):

1. Connect the radio by USB and switch it on.
2. Download Zadig from <https://zadig.akeo.ie/> and start it.
3. Choose **Multus SDR Control** in the list. If it isn't there, click **Options → List All Devices** first.
4. The driver box should show **libusb-win32**. Click **Install Driver**.

**Never use Zadig on "Multus IQ Sound".** That is the radio's sound device and it must keep its Windows driver.

If you change to the `-WinUSB` firmware later, remove the Zadig driver. With it left on, the radio stops answering in CW. The steps are in [Burning PSoC Firmware](https://github.com/w4mmp-ron/mscc-station/blob/main/docs/MSCC-Burning-PSoC-Firmware.md).

### First start

1. Connect the radio by USB and switch it on.
2. Start MSCC from the **MSCC-NET9** icon. Windows Firewall asks about MSCC.Wpf: click **Allow**.
3. Open the SETTINGS tab. Under **Audio**, choose your speaker or headphones in **Operator (phones) Out**. This is the only setting you must make.
4. To transmit voice, choose your microphone in **Operator (phones) Mic**. For digital modes, see WSJT-X below. Leave what you don't use empty.
5. On the left rail, check **Launch Servers** and leave Host at 127.0.0.1 and Port at 8888.
6. Click **Connect**. The first time, Windows Firewall asks about the three servers, Mscc-trans, mscc-recv and ms-sdr-MKII: click **Allow** for each.

When the radio is connected, the button reads Disconnect and the title bar shows your radio and its firmware (FW).

### Radio firmware

MSCC keeps the calibration in the radio, so the radio's firmware must be new enough. If it isn't, MSCC says "RADIO FIRMWARE UPDATE REQUIRED" after you connect.

Compare the FW number in the title bar with the [Software Versions Addendum](https://github.com/w4mmp-ron/mscc-station/blob/main/docs/manuals/MSCC-Software-Versions-Addendum.pdf). PSoC firmware numbers started again in December 2026: 1.200 is newer than 1.249.

The firmware files come with the installer. How to update: [Updating Firmware](https://github.com/w4mmp-ron/mscc-station/blob/main/docs/manuals/MSCC-Updating-Firmware.pdf). An update keeps your calibration.

### WSJT-X and other digital programs

To your digital program, MSCC looks like a Kenwood TS-2000. You need two extra programs, which MSCC does not install: a virtual audio cable (for example VB-Audio CABLE) for the sound, and a pair of linked COM ports (for example com0com) for control of the radio (CAT).

These steps are for a radio on this PC. With a radio on another computer, use the Remote Audio window (Part 7).

**Once, in MSCC** (SETTINGS tab):

1. **Digital Out** = the cable's input (CABLE Input).
2. **Digital Mic** = the cable's output (CABLE Output).
3. **COM Port** = one port of the pair, Baud 9600.
4. Disconnect and Connect.

**Once, in WSJT-X:**

| Setting | Value |
| --- | --- |
| Rig | Kenwood TS-2000 |
| Serial port | The other port of the pair |
| Baud rate, handshake | 9600, none |
| PTT method | CAT |
| Mode | None (you choose DIG-U in MSCC) |
| Split operation | None |
| Audio input | CABLE Output |
| Audio output | CABLE Input |

Click **Test CAT**, then **Test PTT**. Test PTT puts the radio in transmit: connect an antenna or a dummy load first.

**Each time you operate:**

1. Select **DIG-U** in MSCC. The audio switches to Digital by itself.
2. Keep the WSJT-X transmit tone around 1500 Hz.
3. Click **Tune** in WSJT-X and set **Digital Mic Gain** on the left rail. Keep the ALC meter low, in the green.
4. Leave **AMP** off unless an amplifier is in line and you have done AMP CAL.

### Letting someone else use this radio

To let MSCC on another computer in your home network operate the radio on this PC:

1. Connect as usual, with Launch Servers checked, and leave MSCC open. Closing it stops the servers.
2. Find this PC's address: open Command Prompt, type `ipconfig` and look for **IPv4 Address**.
3. On the other computer, type that address in **Host** and click Connect.

Only one client can operate the radio at a time. To run the servers without MSCC open, use `Start-MsccServers.bat` in `C:\mscc-net9`. `Install-MsccServers-AtBoot.bat` starts them each time you sign in to Windows.

### Troubleshooting

| What you see | What to do |
| --- | --- |
| "Setup needed" when you click Connect | Choose your speaker or headphones in SETTINGS → Audio → Operator (phones) Out. |
| "Setup note" in orange | Only a reminder of something not set, such as a COM port. You can still connect. |
| "Set up audio (Mic) in the Settings tab to transmit voice" | Choose your microphone in SETTINGS → Audio, then Disconnect and Connect. CW and TUN work without one. |
| "Set up digital audio (Digital Mic) ..." | The same, for Digital Mic. |
| You clicked Cancel when the firewall asked | Windows Security → Firewall & network protection → Allow an app through firewall → Change settings. Check the program you cancelled, then start MSCC again. |
| "RADIO FIRMWARE UPDATE REQUIRED" | Update the radio's firmware. See Radio firmware above. |
| "THE RADIO IS NOT ANSWERING ON USB" | Don't update the firmware for this. Close MSCC, check the USB cable, switch the radio off and on, and start MSCC again. |
| "Server Not Responding" | Click Yes to keep waiting or No to close MSCC. Check the USB cable, the radio's power and, for a radio elsewhere, the network. |
| No FW number in the title bar | Disconnect, check the USB cable and the radio's power, then Connect. |
| The radio stops answering in CW | The Zadig driver is still there with `-WinUSB` firmware. See USB driver above. |
| MSCC still talks to the old radio after you changed Host | Disconnect, then Connect. |
| Strange sound, or no sound, after you plugged in or removed a USB device | SETTINGS → Audio → Refresh, choose your devices again, then Disconnect and Connect. |
| The CW paddle does nothing | Check that you are in CW. With the built-in keyer of an MKII radio, "Use external electronic keyer (legacy)" on the CW tab must be off. A Legacy radio has no built-in keyer: use a straight key or an external keyer. |
| WSJT-X keys the radio but the power is very low | Keep the transmit tone around 1500 Hz, turn AMP off if no amplifier is in line, raise Digital Mic Gain, and check the power slider. |
| Nothing helps | SETTINGS → Reset configuration to defaults. Your calibration, favorites and logs are kept. |

### Asking for help

Post on the [Multus forum](https://multussdr.groups.io/g/main/topics). Say what you did, what you expected and what happened, and attach your log files: see **Zip MSCC log files** in Part 7. Make the zip before you restart MSCC, because a restart starts new logs.

### Where MSCC keeps its files

You only need this if someone helping you asks for a file. The files are in `%LocalAppData%\MSCC-NET9`; paste that into the address bar of File Explorer.

| What | File |
| --- | --- |
| Screen, window and other client settings | `MSCC_Client.ini` |
| Last frequency, mode and filters per band | `MSCC_LastUsed.ini`, `MSCC_LastUsed_VFOB.ini` |
| Favorites | `MSCC_Favorites.ini` |
| Remote audio setups | `MSCC_RemoteSetups.ini` |
| Audio devices and COM port | `operator-speaker.ini`, `operator-microphone.ini`, `digital-speaker.ini`, `digital-microphone.ini`, `comm-port.ini` |
| Server settings | `mscc.ini` |
| Calibration files | `power_cal.ini` (QRP CAL), `iq.ini` (TX IQ), `recv-iq.ini` (RX IQ), `amplifier_cal.ini` (AMP CAL), `freq_cal.ini` (FREQ CAL) |
| Copies made by Save settings | `cal`, one folder per kind of radio |
| RADE recordings | `rade-rx` (received), `rade-tx` (sent) |
| Logs | `logs` |

The server settings, calibration files and server logs are on the computer the radio is connected to. The factory calibration tables are in `C:\mscc-net9\factory`.
