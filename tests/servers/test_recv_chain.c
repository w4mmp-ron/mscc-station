/*
 * sdrcore-recv: plays I/Q files through the real receive chain (the audio callback's
 * process_iq_to_stereo: blanker, shift, filter, demodulator, AGC, NR, notch), with modes and filters
 * set by the real UDP commands. No sound card is opened.
 *
 *   test_recv_chain                       generate the test files, play them, check the audio
 *   test_recv_chain play in.wav MODE out.wav   listen to a recording: AM LSB USB CW FM
 *
 * I/Q files: stereo WAV, 96 kHz, 16-bit or 32-bit float, as the radio delivers them (dial = 12 kHz
 * below centre, I/Q reversed). A station at dial + f is therefore at -(12000 + f) Hz in the file.
 */
#define main recv_main
#include "../../rpi/SDRcore-recv-linux/sources/main.c"
#undef main
#include "commands.h"
#include "iq.h"
#include "check.h"
#include <complex.h>
#include <ifaddrs.h>
#include <sys/stat.h>
#include <sys/wait.h>

#define RATE 96000
#define BLK 2048
#define SECS 2
#define P_RX 29010
extern int G_SDRcore_port;
extern iq_stack G_iq_stack[];
static char work[200];

/* ---- WAV ---- */
static void wav_write(const char *path, const float *d, int frames, int ch)
{
    FILE *f = fopen(path, "wb"); int v; short s;
    int bytes = frames * ch * 4;
    fwrite("RIFF", 1, 4, f); v = 36 + bytes; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    v = 16; fwrite(&v, 4, 1, f); s = 3; fwrite(&s, 2, 1, f); s = (short)ch; fwrite(&s, 2, 1, f);
    v = RATE; fwrite(&v, 4, 1, f); v = RATE * ch * 4; fwrite(&v, 4, 1, f);
    s = (short)(ch * 4); fwrite(&s, 2, 1, f); s = 32; fwrite(&s, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f); fwrite(d, 4, (size_t)frames * ch, f); fclose(f);
}
static float *wav_read(const char *path, int *frames)
{
    FILE *f = fopen(path, "rb"); char id[4]; unsigned len; short fmt = 0, ch = 0, bits = 0; int rate = 0; float *out = NULL;
    if (!f) { perror(path); exit(2); }
    fseek(f, 12, SEEK_SET);
    while (fread(id, 1, 4, f) == 4 && fread(&len, 4, 1, f) == 1) {
        if (!memcmp(id, "fmt ", 4)) {
            unsigned char b[64]; fread(b, 1, len < 64 ? len : 64, f); if (len > 64) fseek(f, len - 64, SEEK_CUR);
            memcpy(&fmt, b, 2); memcpy(&ch, b + 2, 2); memcpy(&rate, b + 4, 4); memcpy(&bits, b + 14, 2);
            if (fmt == -2) memcpy(&fmt, b + 24, 2);
        } else if (!memcmp(id, "data", 4)) {
            int n = (int)(len / (bits / 8) / 2), i;
            if (ch != 2 || rate != RATE || !((fmt == 3 && bits == 32) || (fmt == 1 && bits == 16))) {
                printf("%s: need stereo, 96000 Hz, 16-bit or float (is %d ch, %d Hz, %d bit)\n", path, ch, rate, bits); exit(2);
            }
            out = malloc((size_t)n * 8);
            if (bits == 32) fread(out, 8, (size_t)n, f);
            else for (i = 0; i < n * 2; i++) { short s; fread(&s, 2, 1, f); out[i] = s / 32768.0f; }
            *frames = n; break;
        } else fseek(f, len + (len & 1), SEEK_CUR);
    }
    fclose(f); return out;
}

/* ---- commands, sent as ms-sdr does ---- */
static void cmd(int op, int value)
{
    static int s = -1; unsigned char b[5]; struct sockaddr_in a = { 0 };
    if (s < 0) s = socket(AF_INET, SOCK_DGRAM, 0);
    b[0] = (unsigned char)op; memcpy(b + 1, &value, 4);
    a.sin_family = AF_INET; a.sin_port = htons(P_RX); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    sendto(s, b, 5, 0, (struct sockaddr *)&a, sizeof a);
    usleep(15000);
}
enum { W_AM, W_LSB, W_USB, W_CW, W_TUNE, W_FM };

/* ---- signals: s(t) is the station's complex signal, 0 Hz = the dial ---- */
typedef double complex (*iq_signal)(double t);
static double par1, par2, par3, noise_rms, off_tune;
static double gauss(void)
{ return sqrt(-2 * log((rand() + 1.0) / (RAND_MAX + 2.0))) * cos(2 * M_PI * rand() / RAND_MAX); }
static double complex tone(double t) { return par2 * cexp(2 * M_PI * I * par1 * t); }
static double complex two(double t) { return 0.05 * (cexp(2 * M_PI * I * par1 * t) + cexp(2 * M_PI * I * par2 * t)); }
static double complex am(double t) { return par1 * (1 + par2 * sin(2 * M_PI * 1000 * t)); }
static double complex fm(double t)       /* par1 level, par2 deviation, 1 kHz tone; par3 deviation at 100 Hz */
{ return par1 * cexp(I * (-(par2 / 1000) * cos(2 * M_PI * 1000 * t) - (par3 / 100) * cos(2 * M_PI * 100 * t))); }
static double complex nothing(double t) { (void)t; return 0; }
static double complex step(double t) { return (t < SECS / 2.0 ? 0.001 : 0.1) * cexp(2 * M_PI * I * 1000 * t); }

static float audio[RATE * 120]; static int audio_n; static int audio_bad;
static void play_file(const char *path)
{
    int n, i, b; float *iq = wav_read(path, &n); static float out[BLK * 2];
    audio_n = 0; audio_bad = 0;
    for (b = 0; b + BLK <= n && audio_n + BLK <= (int)(sizeof audio / 4); b += BLK) {
        process_iq_to_stereo(iq + b * 2, out, BLK);
        for (i = 0; i < BLK; i++) { audio[audio_n++] = out[i * 2]; if (!isfinite(out[i * 2])) audio_bad = 1; }
    }
    free(iq);
}
static void play(const char *name, iq_signal s)
{
    static float iq[RATE * SECS * 2]; char path[300]; int i, n = (int)(RATE * SECS);
    srand(1);
    for (i = 0; i < n; i++) {
        double t = (double)i / RATE;
        double complex z = s(t) * cexp(2 * M_PI * I * (12000 + off_tune) * t);
        if (noise_rms > 0) z += noise_rms * (gauss() + I * gauss());
        iq[i * 2] = (float)creal(z); iq[i * 2 + 1] = (float)-cimag(z);     /* spectrum reversed: -(12000 + f) */
    }
    snprintf(path, sizeof path, "%s/%s.wav", work, name);
    wav_write(path, iq, n, 2);
    play_file(path);
}
/* second half of the audio, after filters and AGC have settled */
static double level(double f)
{
    double complex a = 0; int i, n0 = audio_n / 2, n = audio_n - n0; double w = 0;
    for (i = 0; i < n; i++) {
        double h = 0.5 - 0.5 * cos(2 * M_PI * i / n); w += h;
        a += h * audio[n0 + i] * cexp(-2 * M_PI * I * f * i / RATE);
    }
    return 2 * cabs(a) / w;
}
static double rms(void)
{ double s = 0; int i, n0 = audio_n / 2; for (i = n0; i < audio_n; i++) s += (double)audio[i] * audio[i]; return sqrt(s / (audio_n - n0)); }
static double db(double x) { return 20 * log10(x + 1e-12); }
static double rest_db(double f)      /* everything but the tone, relative to the tone */
{ double a = level(f), t = a * a / 2, r = rms(); r *= r; return 10 * log10((r > t ? r - t : 1e-12) / t); }

static void ssb(void)
{
    int m;
    for (m = W_LSB; m <= W_USB; m++) {
        const char *n = m == W_USB ? "USB" : "LSB"; double s = m == W_USB ? 1 : -1; char file[40];
        cmd(CMD_SET_MAIN_MODE, m); cmd(CMD_SET_BW_HICUT, 3); cmd(CMD_SET_BW_LOCUT, 3);
        par1 = s * 1000; par2 = 0.05; sprintf(file, "%s-tone", n); play(file, tone);
        CHECK(!audio_bad && level(1000) > 0.1 && rest_db(1000) < -40, "%s: 1 kHz tone, level %.2f, everything else %.0f dB", n, level(1000), rest_db(1000));
        par1 = s * 1000; par2 = -s * 1600; sprintf(file, "%s-other-sideband", n); play(file, two);
        CHECK(db(level(1600) / level(1000)) < -50, "%s: other sideband %.0f dB", n, db(level(1600) / level(1000)));
        par1 = s * 1000; par2 = s * 4000; sprintf(file, "%s-off-channel", n); play(file, two);
        CHECK(db(level(4000) / level(1000)) < -60, "%s: signal outside the 2.7 kHz filter %.0f dB", n, db(level(4000) / level(1000)));
        par1 = s * 300; par2 = s * 2400; sprintf(file, "%s-passband", n); play(file, two);
        CHECK(fabs(db(level(300) / level(2400))) < 1.5, "%s: 300 Hz and 2400 Hz pass alike (%.1f dB)", n, db(level(300) / level(2400)));
    }
    par1 = 1000; par2 = 0.05; noise_rms = 0.01; play("USB-noise", tone); noise_rms = 0;
    CHECK(level(1000) > 0.1 && rest_db(1000) < -20, "USB: tone in noise, noise %.0f dB", rest_db(1000));
}
static void agc_meter(void)
{
    double q; int i, n; double quiet = 0, loud = 0, a, b;
    cmd(CMD_SET_MAIN_MODE, W_USB); cmd(CMD_SET_BW_HICUT, 3);
    play("AGC-step", step); n = audio_n;
    for (i = n * 3 / 10; i < n * 45 / 100; i++) quiet += audio[i] * audio[i];
    for (i = n * 8 / 10; i < n * 95 / 100; i++) loud += audio[i] * audio[i];
    q = 10 * log10(loud / quiet);
    CHECK(fabs(q) < 6 && loud > 0, "AGC: 40 dB stronger signal gives %.1f dB more audio", q);
    par1 = 1000; par2 = 0.001; play("METER-weak", tone); a = mystate.peakRxSignalDbm;
    par2 = 0.1; play("METER-strong", tone); b = mystate.peakRxSignalDbm;
    CHECK(fabs(b - a - 40) < 1, "S-meter: 40 dB more signal reads %.1f dB more", b - a);
}
static void am_test(void)
{
    double a;
    cmd(CMD_SET_MAIN_MODE, W_AM); cmd(CMD_SET_BW_HICUT, 1);
    par1 = 0.1; par2 = 0.5; play("AM-50pct", am); a = rest_db(1000);
    CHECK(!audio_bad && level(1000) > 0.05 && a < -30, "AM: 1 kHz at 50%% modulation, level %.2f, everything else %.0f dB", level(1000), a);
    CHECK(db(level(1) / level(1000)) < -30, "AM: carrier taken out of the audio");
    par2 = 0; play("AM-carrier", am);
    CHECK(level(1000) < 0.01, "AM: bare carrier is silent");
}
static void fm_test(void)
{
    double a, b;
    cmd(CMD_SET_MAIN_MODE, W_FM); cmd(CMD_SET_BW_HICUT, 0);
    /* N1: the filter once had a 0-50 Hz gap that removed the carrier of a station on frequency */
    static const int off[] = { 0, 20, 50, -50, 150, -300, 300 };
    unsigned k;
    double loud[7];
    for (k = 0; k < 7; k++) {
        char name[40]; snprintf(name, sizeof name, "FM-off%+d", off[k]);
        off_tune = off[k]; noise_rms = 0; par1 = 0.1; par2 = 3000; par3 = 0; play(name, fm); loud[k] = level(1000);
        CHECK(rest_db(1000) < -60 && fabs(db(loud[k] / loud[0])) < 0.2,
              "FM: station %+d Hz off frequency: distortion %.0f dB, level %+.1f dB", off[k], rest_db(1000), db(loud[k] / loud[0]));
    }
    off_tune = 0; par2 = 0; noise_rms = 0.01; play("FM-pause-on-frequency", fm); a = rms();
    off_tune = 300; play("FM-pause", fm); b = rms(); noise_rms = 0; par2 = 3000;
    CHECK(a < 1.3 * b, "FM speech pause: hiss on frequency %.4f, 300 Hz off %.4f", a, b);
    play("FM-3k", fm); a = level(1000);
    CHECK(!audio_bad && a > 0.005 && rest_db(1000) < -30, "FM: 1 kHz tone, 3 kHz deviation, level %.3f, everything else %.0f dB", a, rest_db(1000));
    par1 = 0.001; play("FM-weak", fm); b = level(1000);
    CHECK(fabs(db(b / a)) < 0.5, "FM: 40 dB weaker station is equally loud (%.1f dB)", db(b / a));
    par1 = 0.1; par2 = 1500; play("FM-1k5", fm); b = level(1000);
    CHECK(fabs(db(b / a) + 6) < 0.5, "FM: half the deviation is 6 dB quieter (%.1f dB)", db(b / a));
    par2 = 3000; par3 = 600; play("FM-ctcss", fm);
    CHECK(db(level(100) / level(1000)) < -20, "FM: 100 Hz repeater tone %.0f dB", db(level(100) / level(1000)));
    par3 = 0; noise_rms = 0.01; play("FM-noise-only", nothing); b = rms();
    CHECK(b < 0.001, "FM: squelch closed on noise (audio %.5f)", b);
    par1 = 0.1; play("FM-in-noise", fm);
    CHECK(level(1000) > 0.7 * a, "FM: squelch opens for a station in noise");
    noise_rms = 0; off_tune = 0;
}
static void cw_test(void)
{
    static const int pitch[] = { 400, 600, 700, 800 }, half[] = { 70, 170 }, wire_bw[] = { 2, 1 };
    int p, w; char file[40];
    cmd(CMD_SET_MAIN_MODE, W_CW);
    for (w = 0; w < 2; w++)
        for (p = 0; p < 4; p++) {
            double c, lo, hi;
            cmd(CMD_SET_CW_BW, wire_bw[w]); cmd(CMD_SET_CW_PITCH, p); cmd(CMD_SET_MAIN_MODE, W_CW);
            /* AGC levels single tones, so read the meter: signal after the filter */
            par2 = 0.01;
            par1 = pitch[p]; sprintf(file, "CW-%d", pitch[p]); play(file, tone); c = mystate.peakRxSignalDbm;
            CHECK(level(pitch[p]) > 0.05, "CW %d Hz pitch, %d Hz filter: station on frequency is heard (%.2f)", pitch[p], w ? 400 : 200, level(pitch[p]));
            par1 = pitch[p] - half[w]; play(file, tone); lo = mystate.peakRxSignalDbm;
            par1 = pitch[p] + half[w]; play(file, tone); hi = mystate.peakRxSignalDbm;
            CHECK(fabs(lo - c) < 3 && fabs(hi - c) < 3, "  filter is centred on the pitch (-%d Hz: %.0f dB, +%d Hz: %.0f dB)", half[w], lo - c, half[w], hi - c);
        }
}
static void extras(void)
{
    double plain;
    cmd(CMD_SET_MAIN_MODE, W_USB); cmd(CMD_SET_BW_HICUT, 3);
    noise_rms = 0.01;
    play("NOISE", nothing); plain = rms();
    cmd(CMD_SET_NR, 50); play("NR", nothing);
    CHECK(!audio_bad && db(rms() / plain) < -2, "noise reduction: noise %.0f dB", db(rms() / plain));
    cmd(CMD_SET_NR, 0);
    noise_rms = 0.0005; par1 = 1000; par2 = 0.05;
    play("NOTCH-off", tone); plain = level(1000);
    cmd(CMD_GET_SET_AUTO_NOTCH, 1); play("NOTCH-on", tone);
    CHECK(!audio_bad && db(level(1000) / plain) < -10, "auto notch: steady tone %.0f dB", db(level(1000) / plain));
    cmd(CMD_GET_SET_AUTO_NOTCH, 0); noise_rms = 0;
}

/* ---- recv-iq.ini ---- */
static void put_iq_ini(const char *text)
{ char p[300]; FILE *f; snprintf(p, sizeof p, "%s/.local/mscc/recv-iq.ini", work); f = fopen(p, "w"); fputs(text, f); fclose(f); }
/* Each file is read in a child process: a parser that crashes or writes past its table is reported,
 * not fatal to the test run. */
static int read_in_child(int (*good)(void))
{ int r = fork(); if (!r) { Init_IQ_structure(); _exit(good() ? 0 : 3); } waitpid(r, &r, 0); return r; }
static int broken_ok(void) { return G_iq_stack[0].iq_offset == 11 && G_iq_stack[2].iq_offset == 22; }
static int old_ok(void) { return G_iq_stack[9].iq_offset == 109 && G_iq_stack[10].iq_offset == 110 && G_iq_stack[11].iq_offset == 111; }
static int long_ok(void) { return G_iq_stack[11].iq_offset == 111 && G_iq_stack[12].iq_offset != 112; }
static void ini(void)
{
    char good[1600] = "", p[300], b[64] = { 0 }; int i, r; FILE *f;
    put_iq_ini("RECORD=0,BAND=0,IQ_OFFSET=11\n\nrubbish\nRECORD=1,BAND=1\nRECORD=2,BAND=2,IQ_OFFSET=22\n");
    r = read_in_child(broken_ok);
    CHECK(r == 0, "recv-iq.ini with blank, cut-off and rubbish lines: good lines are kept%s", WIFSIGNALED(r) ? " (CRASHED)" : "");
    for (i = 0; i < 40; i++) sprintf(good + strlen(good), "RECORD=%d,BAND=%d,IQ_OFFSET=%d\n", i, i, 100 + i);
    put_iq_ini(good);
    r = read_in_child(long_ok);
    CHECK(r == 0, "recv-iq.ini with too many lines does not write past the table%s", WIFSIGNALED(r) ? " (CRASHED)" : "");
    for (good[0] = 0, i = 0; i < 12; i++) sprintf(good + strlen(good), "RECORD=%d,BAND=%d,IQ_OFFSET=%d\n", i < 10 ? i : 0, i, 100 + i);
    put_iq_ini(good);
    r = read_in_child(old_ok);
    CHECK(r == 0, "old recv-iq.ini with RECORD=0 on the last lines is read as before");
    put_iq_ini("OLD CONTENT\n"); snprintf(p, sizeof p, "%s/.local/mscc/recv-iq.ini", work);
    f = fopen(p, "r"); update_iq_ini_file(); fgets(b, sizeof b, f); fclose(f);
    CHECK(!strcmp(b, "OLD CONTENT\n"), "recv-iq.ini: replaced in one step");
}
static void freq_test(void)
{
    extern uint8_t G_Pause_Panadapter, G_Pause_Panadapter_Reload, G_Pan_Flush_History; int k;
    static const int f[] = { 10000000, 10000100, 14200000 };
    G_Pause_Panadapter = G_Pause_Panadapter_Reload = G_Pan_Flush_History = 0;
    for (k = 0; k < 3; k++) { cmd(CMD_SET_MAIN_FREQ, f[k]); CHECK(G_rx_freq == f[k], "receive frequency from ms-sdr is stored (%d)", G_rx_freq); }
    CHECK(!G_Pause_Panadapter && !G_Pause_Panadapter_Reload && !G_Pan_Flush_History, "tuning does not pause or clear the spectrum");
}
static void access_test(void)
{
    struct ifaddrs *l, *i; char lan[40] = ""; int s; unsigned char b[5] = { CMD_SET_MAIN_MODE, W_AM };
    struct sockaddr_in a = { 0 };
    getifaddrs(&l);
    for (i = l; i; i = i->ifa_next)
        if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && ((struct sockaddr_in *)i->ifa_addr)->sin_addr.s_addr != htonl(INADDR_LOOPBACK))
            strcpy(lan, inet_ntoa(((struct sockaddr_in *)i->ifa_addr)->sin_addr));
    if (!lan[0]) { printf("  skip  no network address on this machine\n"); return; }
    cmd(CMD_SET_MAIN_MODE, W_USB);
    s = socket(AF_INET, SOCK_DGRAM, 0);
    a.sin_family = AF_INET; a.sin_port = htons(P_RX); a.sin_addr.s_addr = inet_addr(lan);
    sendto(s, b, 5, 0, (struct sockaddr *)&a, sizeof a); usleep(50000);
    CHECK(mystate.opmode == MODE_USB, "commands from the network are not accepted, only from this machine");
    close(s);
}

int main(int argc, char **argv)
{
    char c[300]; pthread_t t; int rc;
    strcpy(work, "/tmp/mscc-test-recv-XXXXXX"); mkdtemp(work); setenv("HOME", work, 1);
    snprintf(c, sizeof c, "mkdir -p %s/.local/mscc", work); system(c);
    G_fp_logfile = fopen("/tmp/mscc-test-recv.log", "w");
    /* as recv's main() */
    mystate.nfft = FFTSIZE; mystate.filtertaps = FILTERTAPS; mystate.samplerate = SAMPLERATE;
    mystate.frames = mystate.nfft - mystate.filtertaps; mystate.opmode = MODE_LSB;
    setFilterOffsets(75.0f, 2700.0f);
    mystate.iqReversed = 1; mystate.iMult = mystate.qMult = 1.0f;
    mycalstate.Cycle_Count = 65536; mycalstate.calbuffer = calloc(65536, sizeof(sp_cplx));
    initDSP();
    G_volumeLevel = 1.0f; G_all_threads_run = 1; G_SDRcore_port = P_RX;
    if (argc < 2 || strcmp(argv[1], "play")) { only_group = argc > 1 ? argv[1] : NULL; if (GROUP("ini: recv-iq.ini (M8, M9)")) ini(); put_iq_ini("RECORD=0,BAND=0,IQ_OFFSET=0\n"); }
    pthread_create(&t, NULL, UDP_Thread, NULL); usleep(200000);
    cmd(0x80, 0);      /* noise blanker off */
    if (argc == 5 && !strcmp(argv[1], "play")) {
        static const char *names[] = { "AM", "LSB", "USB", "CW", "TUNE", "FM" }; int m;
        for (m = 0; m < 6 && strcasecmp(names[m], argv[3]); m++) ;
        if (m == 6) { printf("mode: AM LSB USB CW FM\n"); return 2; }
        cmd(CMD_SET_MAIN_MODE, m); play_file(argv[2]); wav_write(argv[4], audio, audio_n, 1);
        printf("%d s of audio in %s\n", audio_n / RATE, argv[4]); fflush(NULL); _exit(0);
    }
    if (GROUP("ssb: SSB")) ssb();
    if (GROUP("agc: AGC and S-meter")) agc_meter();
    if (GROUP("am: AM")) am_test();
    if (GROUP("fm: FM")) fm_test();
    if (GROUP("cw: CW filters (H6)")) cw_test();
    if (GROUP("extras: noise reduction and notch")) extras();
    if (GROUP("freq: receive frequency from ms-sdr")) freq_test();
    if (GROUP("access: who may command the receiver (H1)")) access_test();
    rc = check_result("recv");
    snprintf(c, sizeof c, "rm -rf %s", work); system(c);
    fflush(NULL); _exit(rc);
}
