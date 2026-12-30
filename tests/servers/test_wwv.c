/* sdrcore-recv: the WWV time decoder, fed with radio I/Q through recv's real audio callback.
 * Built by check-windows-servers.ps1 (Windows recv) and build-tests.sh (Pi recv). No sound card is opened and no server is run.
 *   test_wwv               the checks
 *   test_wwv hash FREQ     plays a fixed signal with that receive frequency, prints a checksum of the audio */
#define main recv_main
#include "main.c"
#undef main
#include "check.h"
#include "wwv.h"
#ifdef _WIN32
#define SYSTEM "Windows"
#define WWV_LOG "wwv.log"
#define NO_LOG "NUL"
#else
#define SYSTEM "Pi"
#define WWV_LOG "/tmp/mscc-test-wwv.log"
#define NO_LOG "/dev/null"
#endif

#define RATE 96000
#define BLK 2048
#define PI2 6.283185307179586
static double fed;                      /* seconds played since the last start */
static PaStreamCallbackFlags flags;     /* what the sound system reports with the next blocks */
static double wall;                     /* the test's clock, seconds */
static unsigned long (*wwv_real_clock)(void);
static unsigned long test_clock(void) { return (unsigned long) (wall * 1000); }

/* 2026-12-27 18:41:17.30 UTC = day 361. Bits written out by hand: minute 41+n, hour 18, day 361, year 26 */
static int symbol(int sec, int minute)
{
    int i; static const int ones[] = { 5, 6, 23, 25, 30, 36, 37, 40, 41, 50, 52, 56 };
    if (sec == 0) return 3;
    if (sec % 10 == 9) return 2;
    if (sec >= 10 && sec <= 13) return minute % 10 >> (sec - 10) & 1;
    if (sec >= 15 && sec <= 17) return minute / 10 >> (sec - 15) & 1;
    for (i = 0; i < 12; i++) if (ones[i] == sec) return 1;
    return 0;
}
static unsigned rnd = 1;
static double noise(void) { rnd = rnd * 1664525u + 1013904223u; return rnd / 4294967296.0 - 0.5; }
static unsigned long long sum = 14695981039346656037ull;

static void play(double secs)
{
    static float iq[BLK * 2], out[BLK * 2];
    static const double ends[] = { 0.2, 0.5, 0.8, 0 };
    int b, i, blocks = (int) (secs * RATE / BLK + 0.5);
    for (b = 0; b < blocks; b++) {
        for (i = 0; i < BLK; i++) {
            double t = 41 * 60 + 17.3 + fed + (double) i / RATE, p = t - floor(t), m, a;
            int s = (int) t % 60, min = (int) t / 60;
            m = (p >= 0.03 && p < ends[symbol(s, min)] ? 0.18 : 0.032) * sin(PI2 * 100 * p);
            if (p < 0.005 && s != 29 && s != 59) m += 0.95 * sin(PI2 * 1000 * p);
            else if (p > 0.03 && p < 0.99 && s < 45) m += 0.5 * sin(PI2 * 500 * p);
            a = 0.01 * (1 + m);
            p = PI2 * 0.125 * ((b * BLK + i) % 8);              /* 12 kHz: where the dial is */
            iq[i * 2] = (float) (a * cos(p) + 0.004 * noise());
            iq[i * 2 + 1] = (float) (-a * sin(p) + 0.004 * noise());
        }
        sdrAudioCallback(iq, out, BLK, NULL, flags, NULL);
        for (i = 0; i < BLK * 2; i++) { unsigned v; memcpy(&v, &out[i], 4); sum = (sum ^ v) * 1099511628211ull; }
        fed += (double) BLK / RATE;
        wall += (double) BLK / RATE;
    }
}
/* what the client is sent: 0 off, 1 searching, else the time */
static int sent[2000]; static volatile int sents;
static void got(int v) { if (sents < 2000) sent[sents++] = v; }
/* like play(), at the speed of a real radio: the time goes out on the second */
static void hear(double secs)
{ double t0 = wall; unsigned long s0 = wwv_real_clock(); while (wall - t0 < secs) { play((double) BLK / RATE); while (wwv_real_clock() - s0 < (wall - t0) * 1000) Sleep(5); } }
static int in_order(int from)       /* every second once, none left out */
{ int i; for (i = from + 1; i < sents; i++) if (sent[i] != sent[i - 1] + 1) return 0; return sents - from; }
static int collected(void) { wwv_result r; unsigned g; long end; wwv_decode_collected(&r, &g, &end); return (int) ((end + 500) / 1000); }
static int in_log(const char *what)
{ char l[400]; int n = 0; FILE *f; fflush(G_fp_logfile); f = fopen(WWV_LOG, "r"); while (fgets(l, sizeof l, f)) if (strstr(l, what)) n++; fclose(f); return n; }

int main(int argc, char **argv)
{
    pthread_t t; wwv_result r; unsigned gen; long end; double err; unsigned long t0, (*real_clock)(void) = wwv_clock_ms; int i, hash = argc == 3 && !strcmp(argv[1], "hash");
    G_fp_logfile = fopen(hash ? NO_LOG : WWV_LOG, "w");
    mystate.nfft = FFTSIZE; mystate.filtertaps = FILTERTAPS; mystate.samplerate = SAMPLERATE;
    mystate.frames = mystate.nfft - mystate.filtertaps; mystate.opmode = MODE_AM; G_mode = 'A';
    mystate.iqReversed = 1; mystate.iMult = mystate.qMult = 1.0f;
    mycalstate.Cycle_Count = 65536; mycalstate.calbuffer = calloc(65536, sizeof (sp_cplx));
    setFilterOffsets(75.0f, 2700.0f);
    initDSP();
    G_volumeLevel = 1.0f; G_all_threads_run = 1;
    wwv_clock_ms = test_clock;
    wwv_real_clock = real_clock; wwv_send = got;
    pthread_create(&t, NULL, WWV_thread, NULL); Sleep(300);
    if (hash) { G_rx_freq = atoi(argv[2]); play(20); printf("%016llx %d\n", sum, collected()); fflush(stdout); _exit(0); }

    play(3);                               CHECK(collected() == 0, "frequency not known: nothing is collected");
    G_rx_freq = 14200000; play(3);         CHECK(collected() == 0, "not on a WWV frequency: nothing is collected");
    G_rx_freq = 10000000; mystate.opmode = MODE_USB; play(3); CHECK(collected() == 0, "WWV frequency in USB: nothing is collected");
    mystate.opmode = MODE_AM; play(3);     CHECK(collected() == 3, "10 MHz in AM: collecting (%d s)", collected());
    play(3);                               CHECK(collected() == 6, "goes on (%d s)", collected());
    G_rx_freq = 15000000; play(2);         CHECK(collected() == 2, "another WWV frequency: starts over (%d s)", collected());
    G_tx_mode = TRUE; play(1); G_tx_mode = FALSE; play(4); CHECK(collected() == 4, "after transmitting: starts over (%d s)", collected());
    wall += 1; play(2);                    CHECK(collected() == 2, "a second of sound lost: starts over (%d s)", collected());
    flags = paOutputUnderflow; play(1); flags = 0; CHECK(collected() == 3, "speaker late, no radio sound lost: goes on (%d s)", collected());
    flags = paInputOverflow; play(0.01); play((double) BLK / RATE); flags = 0; play(2);
                                           CHECK(collected() == 2, "a short piece of radio sound lost: starts over (%d s)", collected());
    mystate.opmode = MODE_USB; play(1);    CHECK(collected() == 0, "leaving AM: stopped");
    mystate.opmode = MODE_AM; fed = 0; play(130);
    t0 = real_clock();
    i = wwv_decode_collected(&r, &gen, &end);
    printf("        decoding %d s took %lu ms\n", i, real_clock() - t0);
    err = wwv_utc_at(&r, end / 1000.0) - (1798396877.3 + fed);
    CHECK(i > 0 && r.locked, "time and date are found (lead %.0f %.0f %.0f)", r.sync, r.time, r.date);
    CHECK(fabs(err) < 0.06, "right to %.0f ms (receive delay)", err * 1000);
    for (i = 0; i < 100 && !in_log("WWV: TIME"); i++) Sleep(100);
    CHECK(in_log("WWV: TIME 2026-12-27 18:43:") == 1, "the time is in the log, once");
    CHECK(in_log("listening on 10.000 MHz") || in_log("listening on 15.000 MHz"), "the log says where it listens");
    CHECK(sents > 1 && sent[0] == 1, "client: told that it is searching");
    Sleep(700); i = sents; hear(4.3);
    CHECK(in_order(i) >= 4, "client: each second once, none left out (%d)", sents - i);
    CHECK(sent[sents - 1] == (int) floor(1798396877.3 + fed) || sent[sents - 1] == (int) floor(1798396877.3 + fed - 0.1), "client: the right time (%.1f s off)", 1798396877.3 + fed - sent[sents - 1]);
    wall += 1; fed += 1; Sleep(700); i = sents; hear(3.3);
    CHECK(collected() < 5 && in_order(i) >= 3, "client: sound lost, the time runs on (%d)", sents - i);
    {   /* another time, 5 minutes off, received without a mistake: used only when it comes twice */
        double shown = 1798396877.3 + fed - wall; int n = in_log("WWV: TIME");
        fed += 300; flags = paInputOverflow; play((double) BLK / RATE); flags = 0; play(130);
        for (i = 0; i < 150 && !in_log("does not fit the clock, not used: 2026-12-27 18:"); i++) Sleep(100);
        Sleep(1200);
        CHECK(in_log("does not fit the clock, not used: 2026-12-27 18:") == 1 && in_log("WWV: TIME") == n, "a time that does not fit the clock is not used");
        CHECK(fabs(sent[sents - 1] - shown - wall) < 1.5, "client: the clock runs on (%.1f s off)", sent[sents - 1] - shown - wall);
        /* the decoder looks after 120 of the 130 s: on a busy PC it starts over before all is played, so up to 11 s; 131 = did not start over */
        play(1); CHECK(collected() < 12, "and new sound is collected (%d s)", collected());
        play(130);
        for (i = 0; i < 150 && in_log("WWV: TIME") == n; i++) Sleep(100);
        Sleep(1200);
        CHECK(in_log("WWV: TIME") == n + 1, "the same time again, from new sound: used");
        CHECK(fabs(sent[sents - 1] - shown - 300 - wall) < 1.5, "client: gets it (%.1f s off)", sent[sents - 1] - shown - 300 - wall);
    }
    wall += 601; fed += 601; play(0.1); Sleep(1200);
    CHECK(sent[sents - 1] == 1, "client: 10 minutes without a sure time: searching again");
    G_rx_freq = 14200000; play(1);
    for (i = 0; i < 30 && !in_log("WWV: stopped"); i++) Sleep(100);
    CHECK(in_log("WWV: stopped") >= 1 && collected() == 0, "tuned away: stopped");
    CHECK(sent[sents - 1] == 0, "client: told that it is off");
    i = sents; play(1); Sleep(700); CHECK(sents == i, "client: nothing more is sent");
    i = check_result("recv WWV (" SYSTEM ")"); fflush(NULL); _exit(i);
}
