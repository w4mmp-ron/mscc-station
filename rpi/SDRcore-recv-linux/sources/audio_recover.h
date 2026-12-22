#ifndef AUDIO_RECOVER_H
#define AUDIO_RECOVER_H
#include <portaudio.h>
/* 2026-12-22 (H7): notices an audio device that is gone or stands still, and gets it back.
 * The same file in sdrcore-recv and sdrcore-trans. "Radio" = the transceiver's I/Q device,
 * "partner" = the speaker (recv) or the microphone (trans). Without its partner the radio I/Q
 * runs alone. All calls except audio_tick need g_stream_lock. */
typedef struct {
    const char *partner;                        /* "SPEAKER" / "MICROPHONE" */
    int (*open)(int device, int channels);      /* radio + partner; device < 0: radio only. 0 = OK */
    void (*close)(void);                        /* must not wait for a dead device */
    int (*streams_active)(void);                /* 1 = every open stream runs */
    int (*is_open)(void);
    int (*stopped_on_purpose)(void);
    int (*transmitting)(void);
    int partner_is_input;
} audio_core;

extern volatile unsigned audio_ticks;           /* + 1 in every radio I/Q callback */
extern volatile int audio_rescans;              /* + 1 for every new device list */
extern const char *audio_cards_file;            /* /proc/asound/cards */

void audio_track(int *device_index);            /* a device number to keep right after a rescan */
int audio_remap(int device);                    /* number from before the last rescan -> now */
int audio_start(const audio_core *c, int device, int channels);     /* open; remembers what is wanted */
void audio_stopped(void);                       /* closed on request: nothing to watch */
void audio_watch(const audio_core *c);          /* call every 0.5 s */
#endif
