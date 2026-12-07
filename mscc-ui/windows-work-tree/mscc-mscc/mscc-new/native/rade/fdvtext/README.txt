FreeDV RADE V1 callsign text (end-of-over), copied unchanged from freedv/freedv-backend
src/pipeline (commit c649de53, 2026-12-07), BSD-2 (see LICENSE):
  rade_text.cpp/.h, ldpc_encode.cpp/.h, ldpc_decode.cpp/.h, HRA_56_56.h
Same on-air format as freedv-gui. util/ holds two small stand-ins written for MSCC:
  util/logging/ulog.h (logging off) and util/audio_spin_mutex.h (std::atomic_flag spin lock).
Built into mscc_rade.dll by ../build-rade.sh.
