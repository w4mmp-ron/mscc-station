/* sdrcore-recv: the FREQ CAL measurement (freq_cal.c), fed with radio I/Q through recv's real audio callback.
 * Built by check-windows-servers.ps1 (Windows recv) and build-tests.sh (Pi recv). No sound card is opened and no server is run. */
#define main recv_main
#include "main.c"
#undef main
#include "check.h"
#include "freq_cal.h"
#ifdef _WIN32
#define SYSTEM "Windows"
#define NO_LOG "NUL"
#else
#define SYSTEM "Pi"
#define NO_LOG "/dev/null"
#endif
#define RATE 96000
#define BLK 2048
#define PI2 6.283185307179586

/* what is on the air: a carrier d Hz above the dial, and more */
static double d, amp = 0.01, noisy = 0.0, image, voice, tone, fade;
static double at;                       /* s */
static double loud;                     /* sound that comes out */
static unsigned rnd = 1;
static double noise(void) { rnd = rnd * 1664525u + 1013904223u; return rnd / 4294967296.0 - 0.5; }

static void hear(double secs)
{
    static float iq[BLK * 2], out[BLK * 2];
    static double p, pi, pv; int b, i, blocks = (int) (secs * RATE / BLK + 1);
    loud = 0;
    for (b = 0; b < blocks; b++) {
        for (i = 0; i < BLK; i++) {
            double a = amp, x, y;
            at += 1.0 / RATE;
            p = fmod(p + PI2 * (12600 + d) / RATE, PI2); pi = fmod(pi + PI2 * 11400.0 / RATE, PI2);    /* pi: 1200 Hz below the dial */
            if (tone > 0) a *= 1 + 0.6 * sin(PI2 * tone * at);
            if (fade > 0) a *= 0.55 + 0.45 * sin(PI2 * fade * at);
            x = a * cos(p) + image * cos(pi); y = -a * sin(p) - image * sin(pi);
            if (voice > 0) {            /* no carrier: an irregular voice, pitch and loudness wander, with pauses */
                static double pitch, level; static int left, on;
                if (--left < 0) { left = (int) (RATE * (0.25 + 0.3 * noise())); on = noise() > -0.2; pitch = 12600 + 300 * noise(); }
                pitch += 0.12 * noise(); level += (on - level) / 1500;
                pv = fmod(pv + PI2 * pitch / RATE, PI2);
                a = voice * level; x += a * cos(pv); y -= a * sin(pv);
            }
            iq[i * 2] = (float) (x + noisy * noise());
            iq[i * 2 + 1] = (float) (y + noisy * noise());
        }
        sdrAudioCallback(iq, out, BLK, NULL, 0, NULL);
        for (i = 0; i < BLK * 2; i++) loud += out[i] * out[i];
    }
}
static freq_cal_result r; static int run, runs;
static int measure(int range)           /* 1 = there is a result */
{ freq_cal_start(++runs & 15, range, 600); hear(4.6); r.status = 0; return freq_cal_poll(&r, &run) && run == (runs & 15); }

int main(void)
{
    static const double off[] = { 0, 3.217, -3.217, 0.05, -47.31, 612.4, -799.0 };
    int i, bad = 0; double worst = 0, with, without; unsigned v = 0x80000000u | 9u << 24 | 820u << 12 | 600u;
    G_fp_logfile = fopen(NO_LOG, "w");
    mystate.nfft = FFTSIZE; mystate.filtertaps = FILTERTAPS; mystate.samplerate = SAMPLERATE;
    mystate.frames = mystate.nfft - mystate.filtertaps; mystate.opmode = MODE_USB; G_mode = 'C';
    mystate.iqReversed = 1; mystate.iMult = mystate.qMult = 1.0f;
    mycalstate.Cycle_Count = 65536; mycalstate.calbuffer = calloc(65536, sizeof (sp_cplx));
    setFilterOffsets(500.0f, 700.0f);
    initDSP();
    G_volumeLevel = 1.0f; G_all_threads_run = 1; G_rx_freq = 10000000;

    /* the test's idea of "above the dial" is the receiver's: its own CW filter lets this carrier through, and not the image */
    hear(1); hear(1); with = loud; amp = 0; image = 0.01; hear(1); hear(1); without = loud; amp = 0.01; image = 0;
    CHECK(with > 0 && with > without * 100, "the carrier is where the receiver listens (%.3g, image %.3g)", with, without);

    CHECK(FREQ_CAL_REQUEST(v) && FREQ_CAL_RUN(v) == 9 && FREQ_CAL_RANGE(v) == 820 && FREQ_CAL_PITCH(v) == 600, "request from ms-sdr is read");
    CHECK(!FREQ_CAL_REQUEST(19999950u), "a frequency from an older ms-sdr is no request");

    noisy = 0.002;
    for (i = 0; i < (int) (sizeof off / sizeof *off); i++) {
        d = off[i];
        if (!measure(820) || r.status != FREQ_CAL_OK || fabs(r.offset - d) > 0.02) { bad++; printf("        %.3f: %.3f, status %d\n", d, r.offset, r.status); }
        if (fabs(r.offset - d) > worst) worst = fabs(r.offset - d);
    }
    CHECK(!bad, "carrier up to 800 Hz off: right, sign too (worst %.4f Hz, %.0f dB)", worst, r.db);
    d = 1.5; image = 0.1;       CHECK(measure(400) && r.status == FREQ_CAL_OK && fabs(r.offset - d) < 0.02, "20 dB stronger station 1200 Hz lower does not matter (%.3f)", r.offset);
    image = 0; tone = 500;      CHECK(measure(820) && r.status == FREQ_CAL_OK && fabs(r.offset - d) < 0.02, "WWV with its 500 Hz tone: the carrier is taken (%.3f)", r.offset);
    tone = 0; fade = 0.35;      CHECK(measure(400) && r.status == FREQ_CAL_OK && fabs(r.offset - d) < 0.4, "deep fading (%.3f, status %d)", r.offset, r.status);
    fade = 0; amp = 0.001; noisy = 0.05;
    CHECK(measure(400) && r.status == FREQ_CAL_OK && fabs(r.offset - d) < 0.1, "weak carrier that a fixed level would refuse (%.3f, %.0f dB)", r.offset, r.db);
    amp = 0; for (i = bad = 0, worst = 0; i < 12; i++) { if (!measure(820) || r.status != FREQ_CAL_WEAK) bad++; if (r.db > worst) worst = r.db; }
    CHECK(!bad, "only noise, 12 times: too weak (highest %.1f dB)", worst);
    noisy = 0.002; voice = 0.01; for (i = bad = 0; i < 12; i++) { if (!measure(400) || r.status == FREQ_CAL_OK) bad++; printf("        voice: status %d, %.0f dB\n", r.status, r.db); }
    CHECK(!bad, "a voice is not taken for a carrier (%d of 12)", bad);
    voice = 0; amp = 0.01; d = 120; CHECK(measure(100) && r.status != FREQ_CAL_OK, "a carrier outside the range is not used (status %d)", r.status);

    d = 5; freq_cal_start(1, 400, 600); hear(2); freq_cal_stop(); hear(5);
    CHECK(!freq_cal_poll(&r, &run), "stopped: no result");
    freq_cal_start(2, 400, 600); hear(2); d = -7; freq_cal_start(3, 400, 600); hear(4.6);
    CHECK(freq_cal_poll(&r, &run) && run == 3 && fabs(r.offset + 7) < 0.02, "started again: only the new signal counts (run %d, %.3f)", run, r.offset);
    CHECK(!freq_cal_poll(&r, &run), "a result comes once");
    i = check_result("recv FREQ CAL (" SYSTEM ")"); fflush(NULL); _exit(i);
}
