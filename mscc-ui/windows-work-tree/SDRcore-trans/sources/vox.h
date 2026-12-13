/* VOX in sdrcore-trans (Ron 2026-12-13): see vox.c */
#ifndef VOX_H
#define VOX_H

#include <stdint.h>

/* CMD_VOX 0xD6: 16-bit value = (sub << 8) | byte. Same sub codes in ms-sdr and the WPF client. */
#define CMD_VOX              0xD6
#define VOX_SUB_ON           0x01   /* client -> ms-sdr -> trans: 0 off, 1 on */
#define VOX_SUB_THRESHOLD    0x02   /* client -> ms-sdr -> trans: threshold as -dBFS, 0..60 */
#define VOX_SUB_HANG         0x03   /* client -> ms-sdr -> trans: hang time in 10 ms, 20..200 */
#define VOX_SUB_KEY          0x10   /* trans -> ms-sdr: voice heard, key please */
#define VOX_SUB_UNKEY        0x11   /* trans -> ms-sdr: quiet for the hang time, unkey please */
#define VOX_SUB_LEVEL        0x12   /* trans -> ms-sdr -> client: mic peak as -dBFS, 0..60 (60 = floor) */
#define VOX_SUB_TX           0x13   /* ms-sdr -> client + trans: 1 = VOX keyed the transmitter, 0 = not */

void vox_set(uint16_t value);                    /* UDP thread: CMD_VOX from ms-sdr */
int  vox_enabled(void);                          /* VOX switched on */
int  vox_wants_stream(void);                     /* keep the I/Q stream running in receive */
const float *vox_process(const float *in, unsigned long frames, int ch);   /* audio callback */
void *VOX_thread(void *arg);

#endif
