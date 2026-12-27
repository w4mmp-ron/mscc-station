# MSCC review: Core and servers (Phase 1)

2026-12-22, branch `core-review`, code at `7b3f6bc2` (R12-21-0). No code was changed.

## How to read this

- **Basis.** Everything comes from reading the code. Nothing was run on a radio or a Pi, no server was started, and nothing was keyed. Two items were also checked with a small offline model; they say so.
- **Pi / Windows.** Line numbers are for the Pi files unless marked `Win`. "Both" means I found the same code in the Windows file too. Where neither is stated, Windows still has to be checked before fixing.
- **Not covered.**
  - The Avalonia client is not in this repo (removed 2026-12-04), so it could not be reviewed.
  - `factory_seed.c`, the trans `mscc_resampler.cpp`, and the unused old Windows source files were not reviewed.
  - `MainViewModel.cs` (9512 lines) was read only around connect, disconnect, transmit, calibration, SWR and CAT.
- **Threads.** The servers mostly run without locks, and you have confirmed that has worked for years. I list only the races with a visible result, and rank them by that result.

Paths used below:

| Short name | Folder |
|---|---|
| `ms-sdr` | `rpi/ms-sdr-linux/source` (Win: `mscc-ui/windows-work-tree/ms-sdr-MKII/source`) |
| `recv` | `rpi/SDRcore-recv-linux/sources` (Win: `.../SDRcore-recv/sources`) |
| `trans` | `rpi/SDRcore-trans-linux/sources` (Win: `.../SDRcore-trans/sources`) |
| `Core`, `WPF` | `mscc-ui/windows-work-tree/mscc-mscc/mscc-new/src/MSCC.Core`, `MSCC.Wpf` |

## Status, 2026-12-22 (Phase 2, first batch)

Fixed, one commit each, Pi and Windows: **C1, H1, H2, H5, H6, M1, M8, M9, N1**. Second batch: **H3, H4** (Pi and Windows) and **H7** (Pi). Everything else is open.
Line numbers below are for the code before the fixes.

Tested with `tests/run-tests.ps1` (simulated radio). The Windows servers are only compiled there, and nothing has been tried on a real radio or Pi yet.

What changes in use:
- **H1:** a script or remote-phones program on a PC works only while MSCC on that same PC is connected. On the radio's own machine scripts work as before. `set-audio-device.py --direct` works only there.
- **H1:** if only sdrcore-trans restarts during a session, it takes remote mic audio from any sender until the next connect.
- **H2:** the client reconnects by itself after a break. PTT and TUN are always off afterwards.
- **H3:** radio off or USB out: transmit goes off, the client gets a message, and ms-sdr tries for at least 30 s to reach the radio. When it is back it gets PTT off first, then its settings. If it stays away ms-sdr stops, as before.
- **H4:** client lost during a calibration: the server ends it, goes back to the frequency and mode from before and stores nothing.
- **H7:** speaker or mic unplugged: the radio audio goes on without it, and the device is used again when it is back (not during transmit). A server started without its radio or speaker still stops, as before.

## Summary

| ID | Severity | Problem | Where |
|---|---|---|---|
| C1 | Critical | Radio stays in transmit when the client disconnects or is lost | ms-sdr, WPF |
| H1 | High | Any device on the network can key, tune or stop the station | all servers |
| H2 | High | After a connection drop the client never really reconnects | ms-sdr, Core |
| H3 | High | One failed USB exchange with the radio ends the server | ms-sdr |
| H4 | High | Client lost during calibration leaves the server in calibration | ms-sdr |
| H5 | High | Unkey from TUNE can be refused | ms-sdr |
| H6 | High | CW filter is off-centre at 700 and 800 Hz pitch | recv |
| H7 | High | Unplugged audio device is never noticed or recovered | recv, trans |
| M1-M16 | Medium | See below | |
| L1-L14 | Low | See below | |
| B1-B12 | Structure | Logic in the WPF client that belongs in Core | WPF |

---

## Critical

### C1. The radio stays in transmit when the client disconnects or is lost (both) - FIXED (ba6fdc30)

The servers keep running after a client leaves, which is right. But nothing unkeys what that client had keyed with PTT or TUN.

- **Link lost, client crashed, PC asleep:** after 15-30 s without keep-alive the flusher calls `Session_Release()` (`ms-sdr/main.c:523-526`, Win `main.c:567-571`). That function (`main-controller.c:198-222`, Win `:204-228`) ends VOX transmit only.
- **Disconnect button or closing the window, "connect only" session:** the client sends "leaving" and the server runs the same `Session_Release()` (`main-controller.c:1405-1412`). `StopRadioService` (`WPF/ViewModels/MainViewModel.cs:8146-8198`) and `UdpRadioService.Stop` (`Core/Services/UdpRadioService.cs:370-457`) do not send PTT off or TUN off, except from an open calibration tab.
- There is no transmit time limit anywhere in the servers.
- The unkey added on 2026-12-17 is in `Stop_all` (`main-controller.c:300-311`), so it only covers sessions that also stop the servers.

**Fix idea:** `Session_Release()` unkeys transmit that the client started, and leaves transmit held by local CAT or the foot switch alone. The client also sends PTT off and TUN off before "leaving". The 15-30 s wait after a lost link is worth shortening while keyed.

---

## High

### H1. Any device on the network can control the station (both) - FIXED (6cb39068)

- ms-sdr listens on all interfaces (`main-controller.c:1084`, Win `:1181`). Only the connect (0xFE) and keep-alive (0xF4) commands check who sent them. Everything else is accepted, including PTT (`:1587`), TUNE (`:1596`) and STOP (`:2056`). A second client that was refused with "SESSION IN USE" can still transmit.
- recv (`udp_thread.c:168`, Win `:170`) and trans (`udp_thread.c:120`, Win `:110`) also listen on all interfaces and check nothing, though only ms-sdr on the same machine needs them.
- The remote mic port 9101 takes audio from any sender (`trans/remote_mic.c:338`, Win `:348`). Two senders would be mixed into the transmitted audio.

**Fix idea:** recv and trans command ports listen on 127.0.0.1 only; ms-sdr accepts operating commands only from the session owner or this machine; the mic accepts only the session client's address.

### H2. After a connection drop the client never really reconnects - FIXED (30616e21)

- When the link returns, ms-sdr counts the client's keep-alive (`main-controller.c:1867-1869`) but does not give it the session back. Spectrum, meters and server keep-alive stay off.
- The client sends the connect command only at Start (`UdpRadioService.cs:355`). "Yes = Continue" in the warning just resets a timer (`:361`, `MainViewModel.cs:9221-9225`), so the same warning returns. Only Disconnect then Connect works.
- A client restarted on the same address and port while the old session is still held gets only version and status back (`main-controller.c:1290-1308`). Frequency, band, controls and power are not sent.
- From a different port it is refused for up to about 30 s.

**Fix idea:** the client repeats the connect command while the server is silent; the server sends the full state again when the owner reconnects.

### H3. One failed USB exchange with the radio ends the server (both) - FIXED (2e08be15)

After 4 failed tries (most commands) ms-sdr calls `Stop_all(0, STOP_PROFICIO_COMMS)`, which ends in `abort()` (`main-controller.c:799-802`, `:341-345`; `main.c:854`, `:920`; Win `:836`, `:352`, `main.c:936`, `:1002`). The USB device is never reopened, and PTT off is skipped on this path. A loose cable or RF on USB therefore ends the session, possibly with the radio keyed.

**Fix idea:** close and reopen the USB device for some seconds, send PTT off first when it returns, and tell the client meanwhile.

### H4. Client lost during calibration leaves the server in calibration (both) - FIXED (2ff6d54f)

- Power and I/Q calibration set `G_calibration_mode` (`power_calibration.c:762`, `iq.c:173`). It is cleared only by commands from the client (`power_calibration.c:839`, `main-controller.c:2088`; Win `power_calibration.c:761`, `iq.c:174`). `Session_Release()` does not touch it.
- The next client's mode changes then don't reach the radio (`main.c:950`), and the frequency is still the calibration frequency.
- A frequency calibration keeps running with no client and still writes its result.

### H5. Unkey from TUNE can be refused (both) - FIXED (39db1159)

`Tune_button()` does nothing while `G_check_bias` is set, for off as well as on (`main.c:669-692`, Win `:708`). The client sets that flag through the amplifier bias check (`amplifier.c:140`). The SWR fault path uses the same function (`swr_wifi_meter.c:791`), so a fault during a bias check may not unkey a TUNE.

**Fix idea:** only "on" may be refused, never "off".

### H6. CW filter is off-centre at 700 and 800 Hz pitch (both) - FIXED (8a5d76da)

The pitch choices changed to 400/600/700/800 Hz (`recv/udp_thread.c:1106-1121`), but the filter table still has the old 400/600/800/1000 Hz centres (`:476-524`, Win `:481-523`):

| Pitch | Filter | Passes | Result |
|---|---|---|---|
| 700 Hz | 200 Hz | 700-900 Hz | tone on the lower edge |
| 800 Hz | 200 Hz | 900-1100 Hz | tone outside the filter |
| 700 Hz | 400 Hz | 600-1000 Hz | off-centre |
| 800 Hz | 400 Hz | 800-1200 Hz | tone on the lower edge |

400 and 600 Hz are right. This is an easy one to prove with a test.

### H7. An unplugged audio device is never noticed or recovered (Pi) - FIXED (7b8294a8)

- recv has no check that its audio stream is still running. If opening a new speaker fails, there is no fallback (`udp_thread.c:784-791`). Radio input and speaker share one stream (`main.c:532-786`), so a bad speaker also stops receive and spectrum.
- trans opens with fallbacks (`main.c:800-854`), but also never notices a stream that stops later.

**Radio test 2026-12-22 (Windows):** the same gap exists in the Windows recv and trans, and was not fixed there. After the radio's USB was unplugged and plugged in again, ms-sdr found the radio by itself (H3), but the spectrum stayed empty: the I/Q sound device uses the same cable, and recv kept its dead stream. Only a new start of recv brings it back. **2026-12-27:** Windows recv 3.166 / trans 3.187 now open a dead stream again; tried with a headset, not yet with the radio's USB.

### H8. Disconnect does not stop the servers it started (WPF, after H1 and H2) - FIXED

Found in the radio test of 2026-12-22. The client sent "leaving" (0xFE 0) and then stop (0xFF). Since H1, ms-sdr takes the stop only from the connected client or 127.x, so it was refused when the client uses a network address of the same PC (here the VPN address). While it waited, the client also asked for its session again (H2). The next Connect then found the old servers. Now the client stops its keep-alive timer first, sends stop, then "leaving".

---

## Medium

### Connection and audio

**M1. Remote receive audio can stop for about 200 packets (WPF).** - FIXED (be8fea99)
`RemoteAudio/JitterBuffer.cs:64-91`. A packet that arrives late or twice stays in the list for good. The next lost packet then can't be skipped, and audio stops until 200 packets have piled up and are thrown away. An offline model of this code showed a stall of 201 packets for a late packet followed by a lost one, and for a duplicate followed by a lost one. A restarted sender does the same. Clean networks and single lost packets are fine.

**M2. Remote audio delay can only grow (WPF).**
`JitterBuffer.cs:14-20`, `:96-121`. The queue has no upper limit, and nothing corrects for the radio's sound clock running faster than the PC's.

**M3. Disconnect can freeze the client window for up to about 13 s (Core).**
`UdpRadioService.cs:435-441` sleeps and waits for the servers on the calling (window) thread.

**M4. Starting twice, or stopping servers the client didn't start (Core).**
`UdpRadioService.cs:305-359` has no guard against a second Start during the launch wait. Servers that were already running are adopted (`:1675`) but counted as launched, so Disconnect stops them.

**M5. Receive loop has no pause on errors (Core).**
`Protocol/UdpRadioTransport.cs:97-128`. On Windows, a server that is not running makes each receive fail at once ("connection reset"), so the loop can spin and fill the log. It also accepts packets from any sender.

**M6. Short packets cause exceptions (Core).**
`UdpRadioService.cs:2276-2279` and `:2286-2357` check for 1 byte, then read 2 or 4.

**M7. CAT program closed while keyed leaves the client in PTT (WPF).**
`RemoteAudio/KenwoodCatPort.cs:109-121`. Only the control-line PTT is released when the port closes; a `TX;` command is not. Server CAT has the same gap (`ms-sdr/comm-port.c`), and no time limit.

### Files and settings

**M8. Settings files are rewritten in place (both).** - FIXED (b8c1cfe2)
A power cut or crash during the write leaves an empty or cut-off file.
- ms-sdr: `startup.c:80`, `user_controls.c:700`, `main-controller.c:2390` and `:2961`, `calibrate.c:182`
- recv: `iq.c:151`, `:186`, `:269`
- trans: `iq.c:116`, `:159`, `power.c:269`, `amplifier.c:28`, `:52`

`power_cal.ini` and the normal `amplifier_cal.ini` save already do it safely (temp file, then rename); the rest can use the same method.

**M9. A damaged settings file crashes the server at every start (Pi; same pattern seen in Win `iq.c`).** - FIXED (347c3600)
Fields are used without checking they were found, and record numbers are not limited to 12.
- recv `iq.c:333-346`
- trans `iq.c:74-81`, `:240-257`, `amplifier.c:104-114`, `power.c:190-208`
- ms-sdr `main-controller.c:3017-3021`

M8 can produce exactly such a file.

**M10. Settings path shared between threads (both).**
`My_getenv` clears and refills one shared buffer that other threads may be reading (`ms-sdr/main.c:203-237`, recv `main.c:81-99`, trans `main.c:982-1016`; Win `main.c:236-255`). A save can occasionally go to a wrong path and be lost.

### Transmit and tuning

**M11. The cores are told "transmit" when the radio refused.**
`main-controller.c:1596-1604` (Win `:1723-1730`), `power_calibration.c:704-715`, `iq.c:52-54`. If TUNE is refused (SWR fault, bias check), receive is still muted. The foot-switch path does this correctly (`main.c:700-705`).

**M12. A tuning step can be lost (both).**
`freq_queue.c:27-119`. A frequency that arrives while the queue is in use is dropped, and a full queue is emptied including the newest entry. The last step of a fast tuning move may not reach the radio. A lock for this exists (`main.c:198-200`) but is not used.

**M13. Server CAT mishandles grouped or split commands.**
`comm-port.c:358-784`, `:809-836`. Several commands in one read run in a fixed order, not the order sent, so `TX;RX;` ends in transmit. A command split over two reads is lost. FM and AM mode numbers are swapped compared with Kenwood (`:656-662` against `:380-396`). The client's own CAT code (`Core/Protocol/KenwoodTs2000.cs`) gets all of this right.

**M14. PTT off waits behind slow commands.**
One thread handles all commands, and several of them sleep: 10 ms per packet to the client (`main-controller.c:471-473`), 100 ms (`user_controls.c:1125`), 1 s (`iq.c:248`). An unreachable SWR meter can delay TUNE by up to about 0.9 s (`swr_wifi_meter.c:508-509`).

### Receiver

**M15. Calibration can make recv stop itself (Pi).**
Each step can wait up to 30 s in the command thread (`recv/udp_thread.c:216`, `:313`). Keep-alives are not read meanwhile, and the watchdog gives up after about 27-30 s (`flusher.c:30-39`). ms-sdr then stops everything.

**M16. Moving the volume slider while muted unmutes (both).**
`recv/udp_thread.c:1467-1469` (Win `:1482-1488`). The next mute command then does nothing (`:1478-1482`).

---

## Low

- **L1.** Microphone device number is not checked on the Pi (`trans/udp_thread.c:1266-1273`); a bad value reads outside the table. Windows checks it (`:1148-1156`).
- **L2.** Mic stream reset runs while the audio thread uses the same data (`trans/remote_mic.c:415-431`): possible click. Sample rate and packet order in the header are ignored (`:364-365`).
- **L3.** AGC and filter values are changed from the command thread while audio runs (`recv/dsputils.c:30-64`, `recv/udp_thread.c:1058-1063`): possible click.
- **L4.** CW pitch is ignored by recv unless a CW filter command came first (`recv/udp_thread.c:1104-1143`). The WPF client always sends both (`MainViewModel.cs:7648`), so it matters only for other clients.
- **L5.** With no SWR meter address set, any device can report or clear an SWR fault (`swr_wifi_meter.c:177-200`, `:780-807`).
- **L6.** A failed calibration write to the radio is marked as done (`power_calibration.c:568-588`).
- **L7.** An unknown band falls back to a real band's calibration record: 160 m or 10 m (`power_calibration.c`, `iq.c`, `amplifier.c`).
- **L8.** Frequency calibration arithmetic: fractions below 0.1 ppm lost, overflow above about 2147 Hz error, divide by zero at frequency 0 (`calibrate.c:344-351`, `:364-369`, `:645-662`).
- **L9.** A failed temperature read sends the old value as new (`proficio-temperature.c:256-259`).
- **L10.** Side-tone volume is reduced twice, and 100 is ignored (`recv/udp_thread.c:887-913`).
- **L11.** "Speaker not found" style messages are sent once per server run, so a later client never sees them (recv `udp_thread.c:1716-1757`, trans `:1608-1656`).
- **L12.** On Windows, both cores show a message box when keep-alive fails, before they stop (Win recv `flusher.c:37`, trans `flusher.c:72`). With nobody at the PC, the process stays and holds its ports.
- **L13.** The server host name is looked up on the window thread, and a failed lookup throws (`Core/Protocol/UdpRadioTransport.cs:32-73`). The "CW pitch" report is logged but never passed on (`UdpRadioService.cs:2275-2283`).
- **L14.** `SwrMeterService.cs`: fast Stop/Start can mix old and new sockets, and the error loop has no pause.

---

## Pi and Windows servers have drifted

Lines that differ after ignoring spacing. Many are platform code or log text; this only shows where to look.

| File | Different lines |
|---|---|
| trans `main.c` / `udp_thread.c` / `remote_mic.c` / `dsputils.c` | 1327 / 390 / 147 / 201 |
| recv `main.c` / `dsputils.c` / `udp_thread.c` | 1028 / 151 / 25 |
| ms-sdr `main.c` / `usbcmd.c` / `main-controller.c` / `comm-port.c` / `user_controls.c` | 479 / 436 / 387 / 361 / 232 |

Every server fix has to be made twice. The parts with no hardware in them (filters, demodulators, AGC, CAT parser, settings files) could be one shared source, which would also make them testable.

---

## Logic in the WPF client that belongs in Core

Core today is the protocol, a few state classes and the CAT parser. Most operating rules are in `MainViewModel.cs`, so another client must copy them.

| ID | What | Where (WPF) | Why it matters |
|---|---|---|---|
| B1 | Connect sequence: what is sent after Start, and in what order | `ViewModels/MainViewModel.cs:7991-8085` | needed for H2 |
| B2 | Disconnect sequence and unkeying | `:8146-8198`, `:5124-5165` | C1 |
| B3 | PTT, TUNE and 2-TONE rules, and when transmit is blocked | `:1579-1716`, `:5676-5742` | safety |
| B4 | SWR fault: force receive, block transmit, clear after 3 s | `:9272-9345`, `:9420` | safety |
| B5 | RADE V1/V2 streams, level control and resampling | `RemoteAudio/RadeEngine.cs` | also needed for the Phase 2 RADE tests |
| B6 | RADE VOX and end-of-over timing | `ViewModels/MainViewModel.Vox.cs`, `:5700-5735` | |
| B7 | Remote audio: jitter buffer, mic packets, EQ | `RemoteAudio/JitterBuffer.cs`, `RemoteMicSender.cs`, `PlaybackEq.cs`, `Biquad.cs` | M1, M2; only the sound device part is Windows-only |
| B8 | Power, amplifier, I/Q and frequency calibration steps | `:3444-5165`, `:5785-6145`, `MainWindow.xaml.cs:1900-2230` | the frequency part is in the window's own code |
| B9 | Band table, default frequencies, band stack, last-used | `:8215-8520` | Core has a separate `BandPlan` |
| B10 | FM repeater offset and split | `:2439-2560` | |
| B11 | Auto tune on band change | `:5587-5675` | keys the transmitter |
| B12 | S-meter scale, CW hold calculation, firmware type table, favorites, FreeDV Reporter | `:468`, `:7705`, `:2092-2140`, `Favorites/`, `Reporter/` | smaller, easy to move |

Suggested order: B1-B4 with their fixes, then B5 and B7, then the rest as they are touched.

---

## Found while testing

### N1. FM is distorted when tuned exactly on frequency (both) - medium - FIXED (d1e29810)

The FM filter starts at 50 Hz (`recv/dsputils.c`, `setFilterOffsets`, "real wsfirBP needs 0<fc1"), so it cuts a narrow gap at 0 Hz, exactly where the carrier of an on-frequency FM station is. In the receive-chain test a 1 kHz tone has -30 dB of distortion on frequency and -88 dB at 300 Hz off, and speech pauses have about 6 times more hiss. AM had the same problem and was fixed with a low-pass filter (`sdrcore.c`, `initDSP`); FM could use the same.

---

## Checked and dropped

- **Auto notch locking up after silence.** I suspected a divide-by-zero in `recv/dsputils.c`. A model with the real constants ran clean after 0-300 ms of silence.
- **Transmit inhibit blocking unkey.** `G_TX_Inhibit` is never set anywhere, so it can't block. The bias flag can (H5).
- **RADE library shared by two threads.** `native/rade/mscc_rade.c` locks both directions properly.

Known and accepted, so not listed: overdrive code, continuous CW carrier, unused CW snap, tuning while transmitting, power-cycling the radio while MSCC runs, and an offline SWR meter lifting the transmit block.

---

## Suggested first batch for Phase 2

1. C1 and H5: always able to unkey.
2. H6: CW filter centres.
3. H2: real reconnect.
4. M1: remote audio stall.
5. H1: who may send commands.
6. M8 and M9: settings files.

H3, H4 and H7 are worth doing but need more care, because they change how the servers behave with real hardware. There are no automated tests in the client solution today, so the suite starts from zero.
