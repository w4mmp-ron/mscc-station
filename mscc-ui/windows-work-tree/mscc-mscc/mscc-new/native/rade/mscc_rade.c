/*
  mscc_rade.c - small shim over librade (freedv/rade_c) for the MSCC WPF client.

  One RADE context (librade allows one), used by two threads:
    transmit: 10 ms of 16 kHz speech in  -> 8 kHz real modem audio out (one modem frame per 40 ms in V2)
    receive:  rade_nin() 8 kHz modem samples in -> 16 kHz speech out (FARGAN)
  Each path has its own lock; open / close take both.
  Loops follow rade_tx_wav.c and rade_rx_wav.c (BSD-2, David Rowe).

  Build: native/rade/build-rade.sh (WSL, MinGW). License of this file: BSD-2, same as rade_c.
*/

#include <string.h>
#include <math.h>
#include <windows.h>

#include "rade_api.h"
#include "rade_dsp.h"
#include "lpcnet.h"
#include "fargan.h"
#include "cpu_support.h"

#define MR_EXPORT __declspec(dllexport)

static CRITICAL_SECTION g_tx_cs, g_rx_cs;
static volatile LONG g_cs_init = 0;
static struct rade *g_r = NULL;
static int g_arch = 0;

/* transmit */
static LPCNetEncState *g_enc = NULL;
static float g_features_in[RADE_NB_TOTAL_FEATURES * 16];
static int g_n_features_in = 0, g_frames_per_mf = 0, g_feat_idx = 0;
static RADE_COMP g_tx_out[4096];

/* receive */
static FARGANState g_fargan;
static int g_fargan_ready = 0, g_cont_frames = 0;
static float g_cont_buf[5 * NB_TOTAL_FEATURES];
static RADE_COMP g_rx_buf[4096];
static float g_feat_out[RADE_NB_TOTAL_FEATURES * 16];

/* last receive status (read without a lock; plain ints / floats) */
static volatile int g_sync = 0, g_mistune = 0;
static volatile float g_snr = 0.0f, g_foff = 0.0f;
static volatile int g_eoo_count = 0;

static void init_locks(void)
{
    if (InterlockedCompareExchange(&g_cs_init, 1, 0) == 0) {
        InitializeCriticalSection(&g_tx_cs);
        InitializeCriticalSection(&g_rx_cs);
        g_cs_init = 2;
    }
    while (g_cs_init != 2) Sleep(0);
}

static short to_s16(float v)
{
    if (v > 32767.0f) v = 32767.0f;
    if (v < -32767.0f) v = -32767.0f;
    return (short)floorf(0.5f + v);
}

static void rx_reset_vocoder(void)
{
    fargan_init(&g_fargan);
    g_fargan_ready = 0;
    g_cont_frames = 0;
}

static void close_locked(void)
{
    if (g_enc) { lpcnet_encoder_destroy(g_enc); g_enc = NULL; }
    if (g_r) { rade_close(g_r); g_r = NULL; rade_finalize(); }
    g_sync = 0; g_mistune = 0; g_snr = 0.0f; g_foff = 0.0f;
}

/* Open RADE. v2 != 0 selects RADE V2. Returns 0 on success. */
MR_EXPORT int mrade_open(int v2)
{
    init_locks();
    EnterCriticalSection(&g_tx_cs);
    EnterCriticalSection(&g_rx_cs);
    close_locked();

    int rc = -1;
    g_arch = opus_select_arch();
    rade_initialize();
    int flags = RADE_VERBOSE_0 | (v2 ? RADE_MODE_V2 : 0);
    g_r = rade_open("", flags);
    if (g_r) {
        g_n_features_in = rade_n_features_in_out(g_r);
        g_frames_per_mf = g_n_features_in / RADE_NB_TOTAL_FEATURES;
        if (g_n_features_in <= (int)(sizeof(g_features_in) / sizeof(float))
            && rade_n_tx_out(g_r) <= 4096 && rade_n_tx_eoo_out(g_r) <= 4096
            && rade_nin_max(g_r) <= 4096) {
            g_enc = lpcnet_encoder_create();
            if (g_enc) {
                g_feat_idx = 0;
                rx_reset_vocoder();
                rc = 0;
            }
        }
        if (rc != 0) close_locked();
    } else {
        rade_finalize();
    }

    LeaveCriticalSection(&g_rx_cs);
    LeaveCriticalSection(&g_tx_cs);
    return rc;
}

MR_EXPORT void mrade_close(void)
{
    init_locks();
    EnterCriticalSection(&g_tx_cs);
    EnterCriticalSection(&g_rx_cs);
    close_locked();
    LeaveCriticalSection(&g_rx_cs);
    LeaveCriticalSection(&g_tx_cs);
}

/* Samples in one speech block (10 ms at 16 kHz). */
MR_EXPORT int mrade_speech_frame(void) { return LPCNET_FRAME_SIZE; }

/* Largest number of modem samples one mrade_tx / mrade_tx_eoo call can write. */
MR_EXPORT int mrade_tx_max(void)
{
    if (!g_r) return 0;
    int a = rade_n_tx_out(g_r), b = rade_n_tx_eoo_out(g_r);
    return a > b ? a : b;
}

/* Transmit: one 10 ms speech block (160 samples, 16 kHz). Writes 0 or one modem
   frame of 8 kHz real samples to out (int16, nominal peak 16384). Returns the count. */
MR_EXPORT int mrade_tx(const short *speech, short *out, int out_max)
{
    int n = 0;
    EnterCriticalSection(&g_tx_cs);
    if (g_r && g_enc) {
        lpcnet_compute_single_frame_features(g_enc, speech,
            &g_features_in[g_feat_idx * RADE_NB_TOTAL_FEATURES], g_arch);
        if (++g_feat_idx >= g_frames_per_mf) {
            g_feat_idx = 0;
            int nt = rade_tx(g_r, g_tx_out, g_features_in);
            if (nt > out_max) nt = out_max;
            for (int i = 0; i < nt; i++)
                out[i] = to_s16(g_tx_out[i].real * RADE_INT16_SCALE);
            n = nt;
        }
    }
    LeaveCriticalSection(&g_tx_cs);
    return n;
}

/* Transmit: end-of-over frame. Also restarts feature collection for the next over. */
MR_EXPORT int mrade_tx_eoo(short *out, int out_max)
{
    int n = 0;
    EnterCriticalSection(&g_tx_cs);
    if (g_r) {
        int nt = rade_tx_eoo(g_r, g_tx_out);
        if (nt > out_max) nt = out_max;
        for (int i = 0; i < nt; i++)
            out[i] = to_s16(g_tx_out[i].real * RADE_INT16_SCALE);
        n = nt;
        g_feat_idx = 0;
    }
    LeaveCriticalSection(&g_tx_cs);
    return n;
}

/* Receive: how many 8 kHz modem samples the next mrade_rx call needs. */
MR_EXPORT int mrade_rx_nin(void)
{
    int n = 0;
    EnterCriticalSection(&g_rx_cs);
    if (g_r) n = rade_nin(g_r);
    LeaveCriticalSection(&g_rx_cs);
    return n;
}

/* Receive: exactly mrade_rx_nin() 8 kHz real samples in. Writes 16 kHz speech
   to out (10 ms blocks, up to frames_per_mf blocks). Returns the speech sample count. */
MR_EXPORT int mrade_rx(const short *in, int n_in, short *out, int out_max)
{
    int n_out = 0;
    EnterCriticalSection(&g_rx_cs);
    if (g_r && n_in <= 4096) {
        for (int i = 0; i < n_in; i++) {
            g_rx_buf[i].real = in[i] * (2.0f / RADE_INT16_SCALE);
            g_rx_buf[i].imag = 0.0f;
        }
        int has_eoo = 0;
        int nf = rade_rx(g_r, g_feat_out, &has_eoo, NULL, g_rx_buf);
        if (has_eoo) g_eoo_count++;

        struct rade_stats st;
        rade_get_stats(g_r, &st);
        int was_sync = g_sync;
        g_sync = rade_sync(g_r);
        g_mistune = rade_mistune(g_r);
        g_snr = rade_snrdB_3k_est(g_r);
        g_foff = rade_freq_offset(g_r);
        if (was_sync && !g_sync)
            rx_reset_vocoder(); /* fresh warm-up at the next sync */

        int frames = nf / RADE_NB_TOTAL_FEATURES;
        for (int fi = 0; fi < frames; fi++) {
            float *feat = &g_feat_out[fi * RADE_NB_TOTAL_FEATURES];
            if (!g_fargan_ready) {
                memcpy(&g_cont_buf[g_cont_frames * NB_TOTAL_FEATURES], feat,
                       NB_TOTAL_FEATURES * sizeof(float));
                if (++g_cont_frames >= 5) {
                    float packed[5 * NB_FEATURES];
                    for (int i = 0; i < 5; i++)
                        memcpy(&packed[i * NB_FEATURES], &g_cont_buf[i * NB_TOTAL_FEATURES],
                               NB_FEATURES * sizeof(float));
                    float zeros[FARGAN_CONT_SAMPLES];
                    memset(zeros, 0, sizeof(zeros));
                    fargan_cont(&g_fargan, zeros, packed);
                    g_fargan_ready = 1;
                }
                continue;
            }
            if (n_out + LPCNET_FRAME_SIZE > out_max) break;
            float fpcm[LPCNET_FRAME_SIZE];
            fargan_synthesize(&g_fargan, fpcm, feat);
            for (int s = 0; s < LPCNET_FRAME_SIZE; s++)
                out[n_out + s] = to_s16(fpcm[s] * 32768.0f);
            n_out += LPCNET_FRAME_SIZE;
        }
    }
    LeaveCriticalSection(&g_rx_cs);
    return n_out;
}

/* Receive status: sync 0/1, SNR dB (3 kHz), frequency offset Hz, mistune +1 high / -1 low / 0,
   end-of-over count since open. */
MR_EXPORT void mrade_status(int *sync, float *snr_db, float *foff_hz, int *mistune, int *eoo_count)
{
    if (sync) *sync = g_sync;
    if (snr_db) *snr_db = g_snr;
    if (foff_hz) *foff_hz = g_foff;
    if (mistune) *mistune = g_mistune;
    if (eoo_count) *eoo_count = g_eoo_count;
}
