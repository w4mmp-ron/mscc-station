/*
 * VOX in sdrcore-trans (Ron 2026-12-13; Windows trans 3.172, Pi trans 3.170). Same file on both.
 * Pi: the mic reaches vox_process() from process_mic_to_iq() at the I/Q rate (96 kHz), also
 * in dual-stream mode (mic ring).
 *
 * The client's VOX settings come from ms-sdr on CMD_VOX (0xD6, see vox.h). While VOX is on:
 * - vox_process() (audio callback) measures the raw mic peak, before Mic Gain and before the
 *   receive mute, on the local mic (Phones) or the network mic (Remote Phones). In voice modes
 *   (USB / LSB / AM / FM, not 2 TONE) it also delays the mic by 50 ms, so the word that keys
 *   VOX still goes out once the radio is in transmit.
 * - vox_wants_stream(): with CW_CARRIER=1 the I/Q stream is stopped in receive, and the local mic
 *   (same stream) with it. VOX keeps the stream running in voice modes, as before CW carrier.
 * - VOX_thread (10 ms): voice at or over the threshold and not transmitting -> VOX_SUB_KEY to
 *   ms-sdr. Quiet for the hang time while VOX holds transmit -> VOX_SUB_UNKEY. Mic level to
 *   ms-sdr every 100 ms for the client's bar. ms-sdr does the keying (Set_PTT: SWR block,
 *   TX inhibit) and answers VOX_SUB_TX, so trans only unkeys what VOX keyed.
 * Not in Digital, Remote Digital (RADE too), CW or TUNE: those have their own keying.
 */
#include "extern.h"
#include "commands.h"
#include "vox.h"
#include <math.h>
#include <string.h>

#ifndef _WIN32
#include <time.h>
#endif

#define VOX_DELAY_FRAMES  4800u   /* 50 ms at 96 kHz */
#define VOX_MAX_FRAMES    4096u
#define VOX_LEVEL_MS      100u
#define VOX_REQ_GAP_MS    250u    /* repeat a key / unkey request at most this often */
#define VOX_FLOOR_DB      60

static volatile int g_vox_on = 0;
static volatile float g_vox_thresh = 0.0316228f;   /* -30 dBFS */
static volatile int g_vox_hang_ms = 500;
static volatile int g_vox_tx = 0;                  /* ms-sdr: VOX keyed the transmitter */
static volatile float g_vox_peak = 0.0f;           /* callback: highest raw sample since read */
static float g_vox_ring[VOX_DELAY_FRAMES * 2u];
static unsigned g_vox_pos = 0;
static float g_vox_out[VOX_MAX_FRAMES * 2u];

static uint32_t vox_now_ms(void) {
#ifdef _WIN32
    return (uint32_t)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u);
#endif
}

/* Voice mode on a voice path: the only case VOX keys in. */
static int vox_voice_mode(void) {
    int m = mystate.opmode;
    if (!(m == MODE_USB || m == MODE_LSB || m == MODE_AM || m == MODE_FM))
        return 0;
    if (mystate.twoToneFlag)
        return 0;
    return G_audio_mode == OPERATOR_AUDIO || G_audio_mode == REMOTE_AUDIO;
}

int vox_enabled(void) {
    return g_vox_on;
}

int vox_wants_stream(void) {
    return g_vox_on && vox_voice_mode();
}

void vox_set(uint16_t value) {
    int sub = (value >> 8) & 0xFF;
    int v = value & 0xFF;

    switch (sub) {
    case VOX_SUB_ON:
        g_vox_on = v ? 1 : 0;
        break;
    case VOX_SUB_THRESHOLD:
        if (v > VOX_FLOOR_DB) v = VOX_FLOOR_DB;
        g_vox_thresh = powf(10.0f, -(float)v / 20.0f);
        break;
    case VOX_SUB_HANG:
        if (v < 20) v = 20;
        if (v > 200) v = 200;
        g_vox_hang_ms = v * 10;
        break;
    case VOX_SUB_TX:
        g_vox_tx = v ? 1 : 0;
        break;
    default:
        break;
    }
    print_time();
    fprintf(G_fp_logfile, "[%d] VOX. set sub 0x%02X value %d: on %d threshold -%d dB hang %d ms vox_tx %d\n",
            line_number++, sub, v, g_vox_on,
            (int)lrintf(-20.0f * log10f(g_vox_thresh > 0.0f ? g_vox_thresh : 1e-3f)),
            g_vox_hang_ms, g_vox_tx);
}

const float *vox_process(const float *in, unsigned long frames, int ch) {
    unsigned long i;
    unsigned long n;
    float p = 0.0f;

    if (!g_vox_on || in == NULL || ch < 1 || frames > VOX_MAX_FRAMES)
        return in;
    n = frames * (unsigned long)ch;
    for (i = 0; i < n; i++) {
        float a = fabsf(in[i]);
        if (a > p)
            p = a;
    }
    if (p > g_vox_peak)
        g_vox_peak = p;
    if (ch > 2 || !vox_voice_mode())
        return in;
    for (i = 0; i < frames; i++) {
        float l = in[i * ch];
        float r = (ch > 1) ? in[i * ch + 1] : l;
        g_vox_out[i * ch] = g_vox_ring[g_vox_pos * 2u];
        if (ch > 1)
            g_vox_out[i * ch + 1] = g_vox_ring[g_vox_pos * 2u + 1u];
        g_vox_ring[g_vox_pos * 2u] = l;
        g_vox_ring[g_vox_pos * 2u + 1u] = r;
        if (++g_vox_pos >= VOX_DELAY_FRAMES)
            g_vox_pos = 0;
    }
    return g_vox_out;
}

static void vox_send(int sub, int val) {
    char buf[5] = { 0 };
    int16_t v = (int16_t)(((sub & 0xFF) << 8) | (val & 0xFF));

    buf[0] = (char)CMD_VOX;
    memcpy(&buf[1], &v, 2);
    if (sendto(ms_sdr_s, buf, (int)sizeof(buf), 0, (struct sockaddr *)&si_ms_sdr, slen) == SOCKET_ERROR) {
        print_time();
        fprintf(G_fp_logfile, "[%d] VOX. send 0x%02X to ms-sdr FAILED\n", line_number++, sub);
    }
}

/* Own thread, every 10 ms. */
void *VOX_thread(void *arg) {
    uint32_t last_voice = 0;
    uint32_t last_req = 0;
    uint32_t last_level = 0;
    float level = 0.0f;
    (void)arg;

    while (G_all_threads_run) {
        uint32_t now = vox_now_ms();
        float p = g_vox_peak;

        g_vox_peak = 0.0f;
        if (!g_vox_on) {
            level = 0.0f;
            Sleep(10);
            continue;
        }
        if (p > level)
            level = p;
        if ((uint32_t)(now - last_level) >= VOX_LEVEL_MS) {
            int db = VOX_FLOOR_DB;
            if (level > 0.0f) {
                db = (int)lrintf(-20.0f * log10f(level));
                if (db < 0) db = 0;
                if (db > VOX_FLOOR_DB) db = VOX_FLOOR_DB;
            }
            vox_send(VOX_SUB_LEVEL, db);
            level = 0.0f;
            last_level = now;
        }
        if (!vox_voice_mode()) {
            /* left the voice modes while VOX held transmit: let go */
            if (g_vox_tx && G_tx_mode && (uint32_t)(now - last_req) >= VOX_REQ_GAP_MS) {
                vox_send(VOX_SUB_UNKEY, 0);
                last_req = now;
                print_time();
                fprintf(G_fp_logfile, "[%d] VOX. unkey request: not a voice mode / path\n", line_number++);
            }
            Sleep(10);
            continue;
        }
        if (p >= g_vox_thresh) {
            last_voice = now;
            if (!G_tx_mode && (uint32_t)(now - last_req) >= VOX_REQ_GAP_MS) {
                vox_send(VOX_SUB_KEY, 0);
                last_req = now;
                print_time();
                fprintf(G_fp_logfile, "[%d] VOX. key request: peak %.1f dBFS\n",
                        line_number++, 20.0f * log10f(p));
            }
        } else if (g_vox_tx && G_tx_mode &&
                   (uint32_t)(now - last_voice) >= (uint32_t)g_vox_hang_ms &&
                   (uint32_t)(now - last_req) >= VOX_REQ_GAP_MS) {
            vox_send(VOX_SUB_UNKEY, 0);
            last_req = now;
            print_time();
            fprintf(G_fp_logfile, "[%d] VOX. unkey request: quiet %d ms\n", line_number++, g_vox_hang_ms);
        }
        Sleep(10);
    }
    return NULL;
}
