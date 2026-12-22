/*
 * Remote operator mic: MsccRemotePhones → SDRcore-trans (MSA1 UDP listen).
 *
 * Client sends CMD_SET_AUDIO_DEVICE=2 (REMOTE_AUDIO) when Phones + REMOTE AUDIO.
 * Digital (0) never uses this path. INI: %LOCALAPPDATA%\MSCC-NET9\remote-mic.ini
 * (PORT only; default 9101).
 */
#ifndef REMOTE_MIC_H
#define REMOTE_MIC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Load remote-mic.ini PORT; bind UDP and start receiver (always, if bind ok). */
void remote_mic_init(void);

void remote_mic_shutdown(void);

/* trans 3.158 (as Pi): empty the ring and re-prime (called when the REMOTE path is selected). */
void remote_mic_reset_stream(void);

/* 2026-12-22: take audio only from this IPv4 address (network order) and from this machine; 0 = this
 * machine only. Until ms-sdr says so the first time (older ms-sdr: never) any sender is taken. */
void remote_mic_set_client(uint32_t ipv4);

/* 1 if UDP listener is running (packets may fill the ring). */
int remote_mic_ready(void);

/*
 * Fill stereo float @ I/Q rate (96 kHz) from 48 kHz mono MSA ring
 * (linear interp + hold-last). Call when G_audio_mode == 2 or 3.
 */
void remote_mic_fill_stereo_96k(float *stereo_interleaved, unsigned frames);

#ifdef __cplusplus
}
#endif

#endif /* REMOTE_MIC_H */
