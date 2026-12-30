/*
 * WWV time code decoder (2026-12-28, as Windows recv 3.170). Runs only in AM with the receive frequency on a WWV frequency.
 * The audio callback only adds up the 100 Hz and 1000 Hz levels per millisecond (after the AM
 * detector, before the AGC). A low-priority thread decodes the last 10 minutes once a minute and
 * writes the time to the log; the client gets it once a second (0x5C). The PC clock is never set and never used for decoding.
 *
 * The code: one pulse of 100 Hz per second, starting 30 ms after the second.
 *   ends at 0.2 s = 0,  0.5 s = 1,  0.8 s = marker,  second 0 has no pulse.
 * Digits are BCD, lowest bit first. Same steps as Decoder.cs of the PC test program (wwv-test).
 */
#include <math.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include "extern.h"
#include "audio_recover.h"          /* audio_ticks: one per audio block, also while transmitting */
#include "wwv.h"

#define WWV_KEEP_MS   600000L           /* decode at most the last 10 minutes */
#define WWV_RING_MS   (WWV_KEEP_MS + 60000L)
#define WWV_FIRST_MS  120000L           /* first try, then every minute */
#define WWV_EVERY_MS  60000L
#define WWV_HOLD_MS   600000L           /* the client's time runs on this long after the last sure one */
#define WWV_JUMP_MS   300.0             /* sound and clock moved apart: sound was lost, start over */
#define WWV_FIT_S     1.0               /* a new time may differ this much from the running clock */
#define WWV_MIN_LEAD  8.0               /* one second can give 6.2 at most: at least two must agree */
#define WWV_LOW       0.22              /* level between pulses, plus what an AGC adds */
#define WWV_DEEP      0.05              /* the real level between pulses on the air */
#define WWV_GAINS     21
#define WWV_DAYS      36525
#define WWV_PI        3.14159265358979323846

static unsigned long real_clock_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (unsigned long) t.tv_sec * 1000ul + (unsigned long) (t.tv_nsec / 1000000);
}
unsigned long (*wwv_clock_ms)(void) = real_clock_ms;

/* ---- collecting: written by the audio callback only ---- */
typedef struct { float tone_re, tone_im, tick_re, tick_im; } wwv_ms;
static wwv_ms *volatile g_ring = NULL;          /* made by WWV_thread */
static volatile long g_count = 0;               /* milliseconds collected since the last start */
static volatile unsigned g_generation = 0;      /* +1 at every start and stop */
static volatile int g_on = 0;
static volatile int g_freq = 0;
static volatile int g_lost = 0;                 /* 1 = start over at the next block */
static volatile int g_again = 0;                /* 1 = this start is a start over on the same frequency */
static float *g_cos100, *g_sin100, *g_cos1000, *g_sin1000;     /* one 10 ms period, made by WWV_thread */
static int g_per_ms, g_at, g_in_ms;
static double g_sum[4];

static int is_wwv(int hz)
{
    static const int f[] = { 2500000, 5000000, 10000000, 15000000, 20000000, 25000000 };
    int i;
    for (i = 0; i < 6; i++) if (hz >= f[i] - 100 && hz <= f[i] + 100) return 1;
    return 0;
}

static int make_tables(int rate)
{
    int i, n = rate / 100;
    float *t = (float *) malloc(4 * n * sizeof (float));
    if (!t) return 0;
    for (i = 0; i < n; i++) {
        t[i] = (float) cos(2 * WWV_PI * 100 * i / rate);          t[n + i] = (float) sin(2 * WWV_PI * 100 * i / rate);
        t[2 * n + i] = (float) cos(2 * WWV_PI * 1000 * i / rate); t[3 * n + i] = (float) sin(2 * WWV_PI * 1000 * i / rate);
    }
    g_cos100 = t; g_sin100 = t + n; g_cos1000 = t + 2 * n; g_sin1000 = t + 3 * n;
    g_per_ms = rate / 1000;
    return 1;
}

void wwv_sound_lost(void) { g_lost = 1; }

int wwv_block(int am_mode)
{
    static unsigned last_block;
    static unsigned long started;
    static double drift;
    int freq = G_rx_freq, want = am_mode && g_ring != NULL && G_tx_mode != TRUE && is_wwv(freq);
    unsigned long now;

    if (!want) {
        if (g_on) { g_on = 0; g_count = 0; g_generation++; }
        return 0;
    }
    now = wwv_clock_ms();
    if (g_on && !g_lost && freq == g_freq && audio_ticks == last_block + 1) {
        double d = (double) (unsigned long) (now - started) - (double) g_count;
        if (fabs(d - drift) < WWV_JUMP_MS) {
            drift += (d - drift) * 0.001;       /* follows the slow difference of the two clocks */
            last_block = audio_ticks;
            return 1;
        }
    }
    /* start, or start over */
    g_lost = 0;
    g_again = g_on && freq == g_freq;
    last_block = audio_ticks;
    started = now;
    drift = 0;
    g_at = g_in_ms = 0;
    memset(g_sum, 0, sizeof g_sum);
    g_count = 0;
    g_freq = freq;
    g_generation++;
    g_on = 1;
    return 1;
}

void wwv_sample(double af)
{
    g_sum[0] += af * g_cos100[g_at];
    g_sum[1] -= af * g_sin100[g_at];
    g_sum[2] += af * g_cos1000[g_at];
    g_sum[3] -= af * g_sin1000[g_at];
    if (++g_at == g_per_ms * 10) g_at = 0;
    if (++g_in_ms == g_per_ms) {
        wwv_ms *m = &g_ring[g_count % WWV_RING_MS];
        m->tone_re = (float) g_sum[0]; m->tone_im = (float) g_sum[1];
        m->tick_re = (float) g_sum[2]; m->tick_im = (float) g_sum[3];
        g_sum[0] = g_sum[1] = g_sum[2] = g_sum[3] = 0;
        g_in_ms = 0;
        g_count++;
    }
}

/* ---- decoding ---- */
typedef struct { double re, im; } cpx;
typedef struct { int s, w; } bit;
static const bit minute_bits[] = { {10, 1}, {11, 2}, {12, 4}, {13, 8}, {15, 10}, {16, 20}, {17, 40} };
static const bit hour_bits[] = { {20, 1}, {21, 2}, {22, 4}, {23, 8}, {25, 10}, {26, 20} };
static const bit day_bits[] = { {30, 1}, {31, 2}, {32, 4}, {33, 8}, {35, 10}, {36, 20}, {37, 40}, {38, 80}, {40, 100}, {41, 200} };
static const bit year_bits[] = { {4, 1}, {5, 2}, {6, 4}, {7, 8}, {51, 10}, {52, 20}, {53, 40}, {54, 80} };
static const int always_zero[] = { 1, 8, 14, 18, 24, 27, 28, 34, 42, 43, 44, 45, 46, 47, 48 };
#define COUNT(a) ((int) (sizeof (a) / sizeof ((a)[0])))

static cpx mean(const cpx *sum, long ms, double from, int len)
{
    long a = (long) rint(from), b = a + len;
    cpx r = { 0, 0 };
    if (a < 0 || b > ms) return r;
    r.re = (sum[b].re - sum[a].re) / len;
    r.im = (sum[b].im - sum[a].im) / len;
    return r;
}
static double power(cpx v) { return v.re * v.re + v.im * v.im; }

static double lead(const double *v, int n, int *best)
{
    double a = -1e300, b = -1e300;
    int i;
    for (i = 0; i < n; i++) {
        if (v[i] > a) { b = a; a = v[i]; *best = i; }
        else if (v[i] > b) b = v[i];
    }
    return a - b;
}

static double fit(const double *ev, const bit *bits, int count, int value)
{
    double s = 0;
    int i;
    for (i = 0; i < count; i++) {
        int unit = bits[i].w >= 100 ? 100 : bits[i].w >= 10 ? 10 : 1;
        if ((value / unit % 10) & (bits[i].w / unit)) s += ev[bits[i].s];
    }
    return s;
}

/* Where does the second start (ms), and how long is it on the sound card's clock? */
static int find_seconds(const cpx *tone, const cpx *tick, long total, double *start, double *len)
{
    enum { SPAN = 60, WIDE = 2 * SPAN + 1 };
    int rough = 0, o, d, k, ppm, secs = (int) (total / 1000) - 1, tried = 0;
    double best = -1e300, top = -1, top_d = 0, top_ppm = 0, sum = 0, sq = 0, avg, sd, *e;

    /* always a pulse at 0.03-0.20, never one at 0.82-0.99 */
    for (o = 0; o < 1000; o += 5) {
        double s = 0;
        long t;
        for (t = o; t + 1000 < total; t += 1000) {
            double on = power(mean(tone, total, t + 30, 170)), quiet = power(mean(tone, total, t + 820, 170));
            s += (on - quiet) / (on + quiet + 1e-20);
        }
        if (s > best) { best = s; rough = o; }
    }
    /* sharpen with the 1000 Hz ticks (5 ms each) */
    *start = rough; *len = 1000;
    e = (double *) malloc((size_t) secs * WIDE * sizeof (double));
    if (!e) return 0;
    for (k = 0; k < secs; k++) {
        double all = 0;
        for (d = 0; d < WIDE; d++) all += e[k * WIDE + d] = power(mean(tick, total, rough + k * 1000.0 + d - SPAN, 5));
        for (d = 0; d < WIDE; d++) e[k * WIDE + d] /= all + 1e-20;
    }
    for (ppm = -200; ppm <= 200; ppm += 4)
        for (d = -SPAN; d <= SPAN; d++) {
            double s = 0;
            int n = 0;
            for (k = 0; k < secs; k++) {
                int i = (int) rint(d + k * ppm * 0.001) + SPAN;
                if (i < 0 || i >= WIDE) continue;
                s += e[k * WIDE + i];
                n++;
            }
            if (n < secs * 0.7) continue;
            s /= n;
            sum += s; sq += s * s; tried++;
            if (s > top) { top = s; top_d = d; top_ppm = ppm; }
        }
    free(e);
    if (tried) {
        avg = sum / tried;
        sd = sq / tried - avg * avg;
        sd = sd > 0 ? sqrt(sd) : 0;
        if (sd > 0 && (top - avg) / sd > 7) { *start = rough + top_d; *len = 1000 * (1 + top_ppm * 1e-6); }
    }
    while (*start >= *len) *start -= *len;
    while (*start < 0) *start += *len;
    return 1;
}

/* One reading of the code. fading = 0: steady pulses, 1: also pulses that fade within the second. */
static int read_code(const cpx (*w)[3], int n, double start, double len, int fading, wwv_result *r)
{
#define L WWV_LOW
#define D WWV_DEEP
    /* level in the three windows for 0, 1, marker, no pulse: plain, lifted by an AGC, real low level, fading */
    static const double shape[4][5][3] = {
        { {1, L, L}, {0.6, 0.33, 1}, {1, D, D} },
        { {1, 1, L}, {0.4, 1, 0.42}, {1, 1, D}, {1, 0.45, D}, {0.45, 1, D} },
        { {1, 1, 1}, {0.37, 0.9, 1}, {1, 1, 1}, {1, 0.6, 0.35}, {0.35, 0.6, 1} },
        { {L, L, L}, {L, L, L}, {D, D, D} } };
#undef L
#undef D
    static const int shapes[2][4] = { {3, 3, 3, 3}, {3, 5, 5, 3} };
    double (*ll)[4], (*ev)[60], *date, score[60], hm[1440], gains[WWV_GAINS];
    double (*fm)[60], (*fh)[24], (*fd)[367], (*fy)[100];
    int kind[60], i, j, k, s, g, o, m, f, d, off = 0, first, frames, m0 = 0, best = 0, year, doy;

    ll = calloc(n, sizeof *ll);
    frames = n / 60 + 2;
    ev = calloc(frames, sizeof *ev);
    fm = calloc(frames, sizeof *fm); fh = calloc(frames, sizeof *fh);
    fd = calloc(frames, sizeof *fd); fy = calloc(frames, sizeof *fy);
    date = calloc(WWV_DAYS, sizeof *date);
    if (!ll || !ev || !fm || !fh || !fd || !fy || !date) {
        free(ll); free(ev); free(fm); free(fh); free(fd); free(fy); free(date);
        return 0;
    }
    memset(r, 0, sizeof *r);
    for (g = 0; g < WWV_GAINS; g++) gains[g] = pow(10, (g * 1.5 - 12) / 20);

    for (k = 0; k < n; k++) {
        double re = 0, im = 0, amp, ur, ui, q = 0, p0 = 0, noise, all = 1e-300;
        int a = k > 7 ? k - 7 : 0, b = k + 7 < n ? k + 7 : n - 1;
        for (j = a; j <= b; j++) { re += w[j][0].re; im += w[j][0].im; }
        amp = sqrt(re * re + im * im) / (b - a + 1);
        if (amp < 1e-12) continue;                      /* silence: no evidence either way */
        ur = re / (b - a + 1) / amp; ui = im / (b - a + 1) / amp;
        for (j = a; j <= b; j++) {
            double a0 = w[j][0].re * ur + w[j][0].im * ui;
            for (i = 1; i < 3; i++) { double v = w[j][i].im * ur - w[j][i].re * ui; q += v * v; }
            p0 += a0 * a0;
        }
        noise = q / 2 / (p0 + 1e-30);                   /* sideways part = noise only */
        for (s = 0; s < 4; s++) {
            double like = 0;                            /* the gain of this second is left open: -12 to +18 dB */
            for (j = 0; j < shapes[fading][s]; j++)
                for (g = 0; g < WWV_GAINS; g++) {
                    double dist = 0, norm = 1;
                    for (i = 0; i < 3; i++) {
                        double v = (w[k][i].re * ur + w[k][i].im * ui) / amp / gains[g] - shape[s][j][i];
                        double var = noise * (i == 0 ? 1.4 : 1) + 0.02;
                        dist += v * v / var;
                        norm *= gains[g] * sqrt(var);
                    }
                    like += exp(-dist / 2) / norm;
                }
            ll[k][s] = like / WWV_GAINS / shapes[fading][s];
        }
        for (s = 0; s < 4; s++) all += ll[k][s];
        for (s = 0; s < 4; s++) ll[k][s] = log(ll[k][s] / all + 2e-3);  /* one bad second can never decide alone */
    }

    /* which second is second 0? kind: 0 = zero, 2 = marker, 3 = none, 9 = data */
    for (i = 0; i < 60; i++) kind[i] = i % 10 == 9 ? 2 : 9;
    for (i = 0; i < COUNT(always_zero); i++) kind[always_zero[i]] = 0;
    kind[0] = 3;
    for (o = 0; o < 60; o++) {
        score[o] = 0;
        for (k = 0; k < n; k++) {
            int kd = kind[((k - o) % 60 + 60) % 60];
            score[o] += kd == 9 ? log(0.5 * exp(ll[k][0]) + 0.5 * exp(ll[k][1])) : ll[k][kd];
        }
    }
    r->sync = lead(score, 60, &off);
    first = off == 0 ? 0 : off - 60;
    frames = (n - first + 59) / 60;
    for (k = 0; k < n; k++) ev[(k - first) / 60][(k - first) % 60] = ll[k][1] - ll[k][0];    /* "1" over "0" */

    /* hour and minute: every minute must be one later than the one before */
    for (f = 0; f < frames; f++) {
        for (i = 0; i < 60; i++) fm[f][i] = fit(ev[f], minute_bits, COUNT(minute_bits), i);
        for (i = 0; i < 24; i++) fh[f][i] = fit(ev[f], hour_bits, COUNT(hour_bits), i);
        for (i = 1; i < 367; i++) fd[f][i] = fit(ev[f], day_bits, COUNT(day_bits), i);
        for (i = 0; i < 100; i++) fy[f][i] = fit(ev[f], year_bits, COUNT(year_bits), i);
    }
    for (m = 0; m < 1440; m++) {
        hm[m] = 0;
        for (f = 0; f < frames; f++) { int v = (m + f) % 1440; hm[m] += fm[f][v % 60] + fh[f][v / 60]; }
    }
    r->time = lead(hm, 1440, &m0);

    /* date (2000 to 2099), also across midnight and New Year */
    for (d = 0, year = 0, doy = 1; d < WWV_DAYS; d++) {
        int last = year % 4 == 0 ? 366 : 365, y2 = year, d2 = doy + 1;
        if (d2 > last) { d2 = 1; y2 = (year + 1) % 100; }
        for (f = 0; f < frames; f++)
            date[d] += m0 + f >= 1440 ? fd[f][d2] + fy[f][y2] : fd[f][doy] + fy[f][year];
        doy = d2; year = y2;
    }
    r->date = lead(date, WWV_DAYS, &best);
    r->first_utc = 946684800.0 + best * 86400.0 + m0 * 60.0;        /* 2000-01-01 */
    r->first_at = (start + first * len) / 1000;
    r->second_len = len / 1000;
    r->reason = r->sync < WWV_MIN_LEAD ? "no WWV time code found" :
                r->time < WWV_MIN_LEAD ? "time code found, too weak to be sure of the time" :
                r->date < WWV_MIN_LEAD ? "time found, too weak to be sure of the date" : "";
    r->locked = !r->reason[0];
    free(ll); free(ev); free(fm); free(fh); free(fd); free(fy); free(date);
    return 1;
}

double wwv_utc_at(const wwv_result *r, double t) { return r->first_utc + (t - r->first_at) / r->second_len; }

static double least(const wwv_result *r)
{
    double v = r->sync < r->time ? r->sync : r->time;
    return v < r->date ? v : r->date;
}

/* sums: running sums, ms + 1 entries each. A time counts when one reading is sure and the best guess
 * of the other is the same time. */
static int decode(const cpx *tone, const cpx *tick, long ms, wwv_result *r)
{
    wwv_result a, b;
    double start, len;
    cpx (*w)[3];
    int n, k, i, ok;
    static const int from[3] = { 30, 230, 530 }, width[3] = { 170, 240, 240 };

    if (!find_seconds(tone, tick, ms, &start, &len)) return 0;
    n = (int) ((ms - start) / len);
    w = malloc(n * sizeof *w);
    if (!w) return 0;
    for (k = 0; k < n; k++) {
        double t = start + k * len, ph = 2 * WWV_PI * 100 * t / 1000, c = cos(ph), s = sin(ph);
        for (i = 0; i < 3; i++) {                       /* the tone is locked to the second */
            cpx v = mean(tone, ms, t + from[i], width[i]);
            w[k][i].re = v.re * c - v.im * s;
            w[k][i].im = v.re * s + v.im * c;
        }
    }
    ok = read_code((const cpx (*)[3]) w, n, start, len, 0, &a) && read_code((const cpx (*)[3]) w, n, start, len, 1, &b);
    free(w);
    if (!ok) return 0;
    if (!a.locked && !b.locked) *r = least(&a) >= least(&b) ? a : b;
    else {
        *r = a.locked ? a : b;
        if (fabs(wwv_utc_at(&a, 0) - wwv_utc_at(&b, 0)) >= 0.5) { r->locked = 0; r->reason = "the two readings differ"; }
    }
    return 1;
}

int wwv_decode_collected(wwv_result *r, unsigned *generation, long *end_ms)
{
    unsigned gen = g_generation;
    long end = g_count, ms, from, i;
    cpx *tone, *tick;
    int ok = 0;

    *generation = gen;
    *end_ms = end;
    if (!g_on || end < 65000) return 0;
    from = end > WWV_KEEP_MS ? (end - WWV_KEEP_MS + 999) / 1000 * 1000 : 0;     /* whole seconds: keeps the tone's phase */
    ms = end - from;
    tone = malloc((ms + 1) * sizeof *tone);
    tick = malloc((ms + 1) * sizeof *tick);
    if (tone && tick) {
        tone[0].re = tone[0].im = tick[0].re = tick[0].im = 0;
        for (i = 0; i < ms; i++) {
            const wwv_ms *m = &g_ring[(from + i) % WWV_RING_MS];
            tone[i + 1].re = tone[i].re + m->tone_re; tone[i + 1].im = tone[i].im + m->tone_im;
            tick[i + 1].re = tick[i].re + m->tick_re; tick[i + 1].im = tick[i].im + m->tick_im;
        }
        if (gen == g_generation) ok = decode(tone, tick, ms, r);
        if (ok) r->first_at += from / 1000.0;           /* from the start of the collection */
    }
    free(tone); free(tick);
    return ok ? (int) (ms / 1000) : 0;
}

static int make_ring(int rate)
{
    wwv_ms *ring;
    if (g_ring) return 1;
    if (rate <= 0 || rate % 1000 != 0 || (!g_cos100 && !make_tables(rate))) return 0;
    ring = calloc(WWV_RING_MS, sizeof *ring);
    if (!ring) return 0;
    g_ring = ring;                                      /* last: from here the audio callback may collect */
    return 1;
}

static void say(const char *text)
{
    print_time();
    fprintf(G_fp_logfile, "[%d] WWV: %s\n", line_number++, text);
}

/* ---- the time for the client: 0 off, 1 searching, else WWV time (Unix seconds), each once a second ---- */
void (*wwv_send)(int value) = Send_wwv_time;
static int g_sure;                                      /* g_sure_utc was the time at g_sure_at */
static double g_sure_utc;
static unsigned long g_sure_at;

/* Returns how many ms WWV_thread may sleep. */
static int tell_client(void)
{
    static int on, freq;
    static unsigned long told;
    static double last;
    unsigned long now = wwv_clock_ms();
    double utc, whole, left;

    if (!g_on || g_freq != freq) {                      /* tuned away */
        g_sure = 0;
        last = 0;
        freq = g_freq;
        if (!g_on) { if (on) wwv_send(0); on = 0; return 500; }
        on = 0;
    }
    if (g_sure && now - g_sure_at > WWV_HOLD_MS) { g_sure = 0; last = 0; }
    if (!g_sure) {
        if (!on || now - told >= 1000) { wwv_send(1); told = now; }
        on = 1;
        return 500;
    }
    on = 1;
    utc = g_sure_utc + (now - g_sure_at) / 1000.0;
    whole = floor(utc);
    /* a new minute's reading moves the time a few ms: never the same second twice */
    if (whole > last || whole < last - 2) { wwv_send((int) whole); last = whole; }
    left = (whole + 1 - utc) * 1000 + 1;
    return left < 500 ? (int) left : 500;
}

/* A sure time that does not fit the running clock is used only when the next one, from new sound, says the same.
 * (2026-12-30: 0.15 s of lost sound in the middle of the 10 minutes gave the year 2077.) */
static int fits_clock(double utc, unsigned long at)
{
    static int other;
    static double other_utc;
    static unsigned long other_at;
    if (!g_sure || fabs(utc - g_sure_utc - (at - g_sure_at) / 1000.0) < WWV_FIT_S
            || (other && fabs(utc - other_utc - (at - other_at) / 1000.0) < WWV_FIT_S)) {
        other = 0;
        return 1;
    }
    other = 1; other_utc = utc; other_at = at;
    return 0;
}

void *WWV_thread(void *arg)
{
    unsigned seen = 0;
    long next = WWV_FIRST_MS;
    int listening = 0;
    char text[300];

    (void) arg;
    setpriority(PRIO_PROCESS, (id_t) syscall(SYS_gettid), 19);      /* this thread only: lowest */
    if (!make_ring((int) mystate.samplerate)) { say("not available (memory or sample rate)"); return NULL; }
    while (G_all_threads_run) {
        unsigned gen = g_generation;
        Sleep(tell_client());
        if (gen != seen) {
            seen = gen;
            next = WWV_FIRST_MS;
            if (g_on) { snprintf(text, sizeof text, g_again ? "sound was interrupted, starting over on %.3f MHz AM" : "listening on %.3f MHz AM", g_freq / 1e6); say(text); }
            else if (listening) say("stopped");
            listening = g_on;
        }
        if (g_on && g_count >= next) {
            wwv_result r;
            long end;
            int used;
            unsigned long at = wwv_clock_ms();
            struct timespec pc;
            clock_gettime(CLOCK_REALTIME, &pc);
            used = wwv_decode_collected(&r, &gen, &end);
            next = end + WWV_EVERY_MS;
            if (!used || gen != g_generation || gen != seen) continue;      /* tuned away meanwhile */
            if (r.locked) {
                double utc = wwv_utc_at(&r, end / 1000.0);
                int fits = fits_clock(utc, at);
                if (fits) { g_sure_utc = utc; g_sure_at = at; g_sure = 1; }
                else wwv_sound_lost();                  /* the next reading comes from new sound only */
                time_t whole = (time_t) floor(utc);
                struct tm t;
                gmtime_r(&whole, &t);
                snprintf(text, sizeof text, "%s %04d-%02d-%02d %02d:%02d:%02d UTC (PC clock %+.1f s), from %d s, lead %.0f %.0f %.0f",
                        fits ? "TIME" : "does not fit the clock, not used:", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec,
                        (double) pc.tv_sec + pc.tv_nsec / 1e9 - utc, used, r.sync, r.time, r.date);
            } else
                snprintf(text, sizeof text, "%s, after %d s, lead %.0f %.0f %.0f (8 needed)", r.reason, used, r.sync, r.time, r.date);
            say(text);
        }
    }
    return NULL;
}

#ifdef WWV_TEST
int wwv_decode_audio(const float *x, int n, int rate, wwv_result *r)
{
    long ms = n / (rate / 1000), i;
    int per = rate / 1000, j, at = 0, ok = 0, p10 = rate / 100;
    cpx *tone = malloc((ms + 1) * sizeof *tone), *tick = malloc((ms + 1) * sizeof *tick);
    if (g_cos100) { free(g_cos100); g_cos100 = NULL; }
    if (tone && tick && make_tables(rate)) {
        tone[0].re = tone[0].im = tick[0].re = tick[0].im = 0;
        for (i = 0; i < ms; i++) {
            double s[4] = { 0 };
            for (j = 0; j < per; j++, x++) {
                s[0] += *x * g_cos100[at]; s[1] -= *x * g_sin100[at]; s[2] += *x * g_cos1000[at]; s[3] -= *x * g_sin1000[at];
                if (++at == p10) at = 0;
            }
            tone[i + 1].re = tone[i].re + s[0]; tone[i + 1].im = tone[i].im + s[1];
            tick[i + 1].re = tick[i].re + s[2]; tick[i + 1].im = tick[i].im + s[3];
        }
        ok = decode(tone, tick, ms, r);
    }
    free(tone); free(tick);
    return ok;
}
#endif
