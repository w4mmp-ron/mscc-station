FreeDV RADE V2 callsign text (streamed data channel, one bit per modem frame), copied unchanged
from freedv/freedv-backend branch radev2-dev, src/pipeline (commit 334e6a3a, 2026-12-07),
the code freedv-gui PR #1664 (RADEV2) builds with. BSD-2 (see LICENSE):
  rade_text.cpp/.h, ldpc_code.h, HRA_56_56.h
util/ = the same two MSCC stand-ins as ../fdvtext (logging off, spin lock).
Its functions have the same names as the V1 code in ../fdvtext, so ../build-rade.sh renames
them rade2_text_* in the object file and hides every other symbol.
