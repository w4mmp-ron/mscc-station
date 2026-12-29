# cw-carrier: PSoC firmware with the stored CW carrier (2026-12-29)

**Never for an installer.** The normal firmware is in the five trees one folder up and has no carrier.

- Copies of the five trees at release R12-29-3 (same source as 1.200 / 3.200 / 4.200 / 5.1 / 2.1), plus the
  stored CW carrier (USB command 0x15) with the 1.247 / 1.248 fix, in all five.
- Changed files in each tree: `basic-plus.h`, `main.c`, `pcm3060.c`, `usbvend.h`, `usbvend01.c`. Nothing else.
- Versions = normal + 20: 1.220 / 6.220, 3.220 / 8.220, 4.220 / 7.220, 5.21, 2.21.
- Images: `Release\<Radio>-cw-carrier-<version>-WinUSB` and `-Zadig`, `.cyacd` and `.hex`.
- Used only by Pi ms-sdr 3.249 and later, on a Pi Zero 2 W with `CW_CARRIER` set in `mscc.ini`. Everywhere else this firmware acts like the normal one.
- **Keep the minor numbers inside 220 - 235 (Geminus 21 - 99):** ms-sdr accepts only these, because the old carrier firmware
  (1.238 - 1.249 and so on) also says it has the carrier and could hang the USB.
- A fix in the normal trees must be copied here by hand.
- **Not tested on a radio.** The same Legacy carrier code was tested in 1.248 (2026-12-21); the other radios never with this fix.

Build: `cyprjmgr -wrk <name>.cywrk -c Debug -build` in each tree (its post-build step fails, that is normal), then
`copy-release.py`, `build-ultimus.py`, `build-zadig.py` from THIS folder.
The build output (`DP8051`, `codegentemp`) of the five trees is not in git; a build makes it again.
