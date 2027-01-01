/* sdrcore-recv: no noise burst when TUN goes on or off in CW (AF5Z, 2026-12-31). Band noise is fed through recv's
 * real audio callback while mode and transmit change in the order and with the pauses seen in Bob's logs.
 * Built by check-windows-servers.ps1 (Windows recv) and build-tests.sh (Pi recv). No sound card is opened and no server is run. */
#define main recv_main
#include "main.c"
#undef main
#include "check.h"
#ifdef _WIN32
#define SYSTEM "Windows"
#define NO_LOG "NUL"
#else
#define SYSTEM "Pi"
#define NO_LOG "/dev/null"
#endif
#define RATE 96000
#define BLK 2048     /* as the audio stream; fastconv works on whole blocks */
#define MS (RATE / 1000)
static float snd[RATE * 10]; static int n;      /* the sound since mark() */
static unsigned rnd = 1;
static double noise(void) { rnd = rnd * 1664525u + 1013904223u; return rnd / 4294967296.0 - 0.5; }
static void mark(void) { n = 0; }
static int now(void) { return n / MS; }
static void hear(int ms)
{
    static float iq[BLK * 2], out[BLK * 2]; int i, end = n + ms * MS;
    while (n < end && n + BLK <= (int) (sizeof snd / sizeof *snd)) {
        for (i = 0; i < BLK * 2; i++) iq[i] = (float) (0.02 * noise());
        sdrAudioCallback(iq, out, BLK, NULL, 0, NULL);
        for (i = 0; i < BLK; i++) snd[n++] = out[i * 2];
    }
}
/* as CMD_SET_MAIN_MODE does */
static void mode(char m)
{
    G_mode = m; mystate.opmode = MODE_USB;
    if (m == 'C') { mystate.lastHRFiltLow = 500; mystate.lastHRFiltHigh = 700; }
    else { mystate.lastHRFiltLow = 100; mystate.lastHRFiltHigh = 5500; }
    setFilterOffsets(mystate.lastHRFiltLow, mystate.lastHRFiltHigh);
    mystate.initDSPflag = TRUE;
}
static double level(int from, int to)           /* ms */
{ double s = 0; int i; for (i = from * MS; i < to * MS; i++) s += snd[i] * snd[i]; return sqrt(s / ((to - from) * MS)); }
static double loudest(int from, int to)         /* loudest 10 ms */
{ double m = 0, l; for (; from + 10 <= to; from += 5) if ((l = level(from, from + 10)) > m) m = l; return m; }
static int first_sound(int from, double limit)  /* ms after from */
{ int t; for (t = from; t + 5 < now(); t++) if (level(t, t + 5) > limit) return t - from; return 99999; }

int main(void)
{
    double usual, top; int k, t_on, t_off, t_mode, back, rc;
    static const int before[] = { 23, 85, 2500 }, after[] = { 70, 160, 210 };
    G_fp_logfile = fopen(NO_LOG, "w");
    mystate.nfft = FFTSIZE; mystate.filtertaps = FILTERTAPS; mystate.samplerate = SAMPLERATE;
    mystate.frames = mystate.nfft - mystate.filtertaps; mystate.opmode = MODE_USB;
    mystate.iqReversed = 1; mystate.iMult = mystate.qMult = 1.0f;
    mycalstate.Cycle_Count = 65536; mycalstate.calbuffer = calloc(65536, sizeof (sp_cplx));
    setFilterOffsets(500.0f, 700.0f); initDSP();
    G_volumeLevel = 1.0f; G_all_threads_run = 1; G_rx_freq = 14050000; G_Monitor = 0; G_tx_mode = FALSE;

    mode('C'); mark(); hear(6000); usual = level(3000, 6000); top = loudest(3000, 6000);
    CHECK(usual > 0, "CW, 200 Hz filter, band noise is heard (level %.4f, loudest 10 ms %.4f)", usual, top);
    for (k = 0; k < 3; k++) {
        mark(); hear(500);
        t_on = now(); mode('T'); hear(before[k]); G_tx_mode = TRUE; hear(1000);
        t_off = now(); G_tx_mode = FALSE; hear(after[k]); t_mode = now(); mode('C'); hear(2500);
        CHECK(level(t_on + 10, t_off) < usual * 0.01, "TUN on, transmit %d ms after the mode: silent at once (%.5f)", before[k], level(t_on + 10, t_off));
        CHECK(level(t_off, t_mode + 145) < usual * 0.01, "TUN off, CW back after %d ms: silent until 145 ms after that (%.5f)", after[k], level(t_off, t_mode + 145));
        back = first_sound(t_mode, usual * 0.3);
        CHECK(back >= 145 && back < 260, "  sound is back %d ms after CW", back);
        CHECK(loudest(t_mode, now()) < top * 1.3, "  and no louder than before TUN (%.1f dB)", 20 * log10(loudest(t_mode, now()) / top));
    }
    mark(); mode('T'); hear(5000); back = first_sound(20, usual * 0.3);
    CHECK(back > 2900 && back < 3100, "TUN refused, TUNE mode without transmit: sound is back after %d ms", back);
    mode('C'); hear(2000);

    G_Monitor = 1; mark(); hear(300); t_on = now(); mode('T'); hear(60); G_tx_mode = TRUE; hear(500); G_tx_mode = FALSE; hear(100); mode('C'); hear(500);
    for (k = t_on, back = 0; k + 60 < now(); k += 20) if (level(k, k + 60) < usual * 0.05) back++;
    CHECK(!back, "MONITOR on: never silent (%d gaps)", back);
    G_Monitor = 0; hear(1500);

    mode('U'); mark(); hear(3000); usual = level(2000, 3000);
    mark(); G_tx_mode = TRUE; hear(500); t_off = now(); G_tx_mode = FALSE; hear(1000);
    CHECK(level(0, t_off) == 0, "PTT in USB: silent");
    back = first_sound(t_off, usual * 0.1);
    CHECK(back < 60, "  sound is back %d ms after PTT, no added wait", back);
    mark(); mode('C'); hear(300); mode('U'); hear(300);
    for (k = 0, back = 0; k + 60 < now(); k += 20) if (level(k, k + 60) < usual * 0.01) back++;
    CHECK(!back, "changing mode without TUN: never silent (%d gaps)", back);
    rc = check_result("recv TUN (" SYSTEM ")"); fflush(NULL); _exit(rc);
}
