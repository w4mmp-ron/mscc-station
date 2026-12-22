# MSCC compared with HDSDR and Quisk (Phase 3)

2026-12-22, branch `core-review`. Nothing has been built; this is the list to pick from.

## How this was done

- **HDSDR 2.81a** and **Quisk 4.2.58**: from their own web pages, help files and change lists (links at the end). Neither program was run.
- **MSCC**: from the code on this branch (WPF client, Core, Pi servers). "Missing" means I searched the code and did not find it.
- The Avalonia client is not in this repo, so I could not check what it already has.

**Size** is how much has to change, not a time:

| Size | Meaning |
|---|---|
| Small | Client and Core only. No server change |
| Medium | One server program (Pi and Windows twin) plus Core and client; or a larger client-only job |
| Large | Several server programs, or a lot of testing on the air |

"In Core" is the part both clients would share. Each client still needs its own button or drawing.

## Worth adding

| # | Feature | Who has it | Size | Why, and what goes in Core |
|---|---|---|---|---|
| 1 | **Transmit time limit. BUILT 2026-12-22** (ms-sdr 3.240 Pi, Windows the same; opcode 0xD7; default 10 minutes; not tried on a radio; CW from a key or keyer is not covered, the radio keys that itself). Unkeys after a set number of minutes | Quisk | Medium | Safety. C1 covers a lost client, but nothing stops a stuck PTT, foot switch or CAT program. The timer must be in ms-sdr so it works whatever the client does. Core: the setting |
| 2 | **Type a frequency** | Both | Small | Today it is wheel, click, band buttons and favorites only. Core: reading "7.074", "7074" or "7074000" and checking the range |
| 3 | **DX cluster spots on the spectrum**, click to tune | Quisk | Medium | The most useful everyday addition for a DXer. No server change. Core: cluster connection, spot list, ageing out old spots |
| 4 | **Record receive audio** to a file | Both | Medium | Good for contacts, and for fault reports from testers. Best done in recv, because with local audio the client never sees the sound. Core: start / stop and file name |
| 5 | **Fixed display while tuning (CTUN)** | Both | Large | The biggest difference in feel: here the picture always moves so the VFO stays in the centre. You already have a plan for it (2026-12-06). Touches ms-sdr, recv, trans and the stored CW carrier |

## Your call

Useful to some operators; I would not start with these.

| # | Feature | Who has it | Size | Opinion |
|---|---|---|---|---|
| 6 | **Manual notch**: put a notch on a carrier by clicking it | HDSDR (up to 10) | Medium | Useful when the automatic notch picks the wrong tone or hurts CW. One or two notches would be enough |
| 7 | **Colored band plan** under the spectrum | Quisk | Small | The US band plan is already in Core, shown only as text |
| 8 | **Peak hold trace** | Quisk | Small | The peak marker exists, a slowly falling peak line does not. Pure Core code |
| 9 | **Voice CQ memory**, with repeat | Quisk | Medium | MSCC has this for CW only. It transmits by itself, so it needs #1 first |
| 10 | **Network CAT (Hamlib)** | Quisk | Medium | Logging and digital programs connect without a virtual COM port. Core: the Kenwood code there now can be the base |
| 11 | **TCI for WSJT-X** | Quisk (since May 2026) | Large | CAT and audio over one network connection, no virtual audio cable. Attractive, but Quisk was still fixing it last month. Better to wait |
| 12 | **SSB / CW squelch** | Quisk (HDSDR has a general squelch) | Medium | MSCC has squelch for FM only |
| 13 | **Waterfall speed**, including very slow | HDSDR | Small | Slow is good for watching band openings |
| 14 | **I/Q recording and playback** | Both | Large | Records the whole band to tune later, about 1.4 GB per hour. Hard on a Pi's SD card. Its best use here would be real signals for the test suite |
| 15 | **Hear both split frequencies**, left / right ear | Quisk | Large | Good for pile-ups. Needs a second receiver in recv. XFC covers part of it |
| 16 | **Synchronous AM (ECSS)** | HDSDR | Medium | Better broadcast listening during fading. Little use on the ham bands |
| 17 | **Keyboard shortcuts** | Both | Small | Must not include PTT by accident |
| 18 | **MIDI controller** as knobs and buttons | Quisk | Medium | Nice with a cheap DJ controller; few would use it |

## Not worth adding

| Feature | Who has it | Why not |
|---|---|---|
| Pure Signal (predistortion) | Quisk, Hermes-Lite 2 only | Needs a sample of the transmitted signal fed back to a receiver while transmitting |
| NR2 / SNB noise reduction | Quisk | They come from the WDSP library, which is GPL. That does not fit the Apache 2.0 license agreed for MSCC. MSCC's own NR already works on a similar principle |
| Several receivers on different bands | Quisk | The radio has one receiver |
| Broadcast station lists (EiBi, HFCC) | HDSDR | For shortwave listeners |
| Recording scheduler, S-meter logging | HDSDR | For unattended monitoring |
| OmniRig, DDE, ExtIO | HDSDR | Ways to connect to other people's radios |
| Wide FM, EME despread, autocorrelation display | HDSDR | Outside what this radio is for |

## What MSCC has that they don't list

- RADE V2 built in, with FreeDV Reporter. Quisk uses the separate FreeDV program; HDSDR says it has no digital modes.
- A CW keyer in the radio with four stored messages and Farnsworth on the paddles.
- Radio calibration (frequency, power, amplifier, I/Q) stored in the radio itself.
- Server on a Raspberry Pi with the operator anywhere on the network, with external SWR meter protection. Quisk has remote operation too, but only for SoftRock, Hermes and HiQSDR radios. HDSDR lists none.

## Before building

- **Suggested order:** 1, 2, 3, 4, then 5 on its own.
- **Current release:** new features stay on this branch, so the release now being tested does not change.
- **Keying:** 1 and 9 can be tested with the simulated radio. Any real transmit test waits for your OK.

## Sources

- HDSDR: https://www.hdsdr.de/ , https://www.hdsdr.de/faq.html , https://www.hdsdr.de/wnew.html
- Quisk: https://james.ahlstrom.name/quisk/help.html , https://james.ahlstrom.name/quisk/docs.html , https://james.ahlstrom.name/quisk/CHANGELOG.txt
