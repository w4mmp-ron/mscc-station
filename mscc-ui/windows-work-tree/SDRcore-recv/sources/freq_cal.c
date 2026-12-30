/*
 * FREQ CAL measurement (2026-12-29), the same file in the Pi and the Windows recv. Replaces the sweep of 101 steps (70 s).
 * The receiver stays on one frequency. 4.1 s of signal are kept at 6000 samples per second; the
 * strongest line of their spectrum is the carrier. Its place gives the frequency, its height over
 * the middle (median) of the spectrum around it tells whether it is a real signal. A carrier must
 * also be at the same place in the first and the second half.
 */
#include <math.h>
#include <string.h>
#include "extern.h"
#include "freq_cal.h"

#define FC_PI       3.14159265358979323846
#define FC_STEP     16                  /* 96000 -> 6000 samples per second */
#define FC_TAPS     128
#define FC_KEEP     24576               /* 4.096 s */
#define FC_FFT      32768               /* 0.18 Hz per line */
#define FC_SETTLE   0.4                 /* s: the radio is still changing frequency and mode */
#define FC_MIN_DB   20.0                /* noise alone reaches about 13 dB */
#define FC_HALF_DB  12.0
#define FC_HALF_HZ  1.5                 /* fading moves a carrier less than this */

enum { FC_IDLE, FC_RUN, FC_FULL };
static volatile int fc_state = FC_IDLE;
static volatile int fc_new;             /* start asked: taken over by the audio callback */
static int fc_run, fc_range, fc_pitch;
static float fc_taps[FC_TAPS];
static float fc_i[FC_KEEP], fc_q[FC_KEEP];

void freq_cal_start(int run, int range, int pitch)
{
    int k;
    double sum = 0.0, t, h[FC_TAPS];

    fc_state = FC_IDLE;
    for (k = 0; k < FC_TAPS; k++) {     /* low pass 3000 Hz, Hamming */
        t = k - (FC_TAPS - 1) / 2.0;
        h[k] = sin(2 * FC_PI * t / 32.0) / (FC_PI * t) * (0.54 - 0.46 * cos(2 * FC_PI * k / (FC_TAPS - 1)));
        sum += h[k];
    }
    for (k = 0; k < FC_TAPS; k++)
        fc_taps[k] = (float) (h[k] / sum);
    fc_run = run;
    fc_range = range < 20 ? 20 : range > 1000 ? 1000 : range;
    fc_pitch = pitch > 1000 ? 1000 : pitch;
    fc_new = 1;
    fc_state = FC_RUN;
}

void freq_cal_stop(void)
{
    fc_state = FC_IDLE;
}

void freq_cal_samples(const sp_cplx *x, int n)
{
    static float hi[FC_TAPS * 2], hq[FC_TAPS * 2];
    static int at, phase, kept;
    static long skip;
    int j, k;

    if (fc_state != FC_RUN)
        return;
    if (fc_new) {
        fc_new = 0;
        at = phase = kept = 0;
        skip = (long) (FC_SETTLE * mystate.samplerate);
    }
    for (j = 0; j < n; j++) {
        hi[at] = hi[at + FC_TAPS] = x[j].real;
        hq[at] = hq[at + FC_TAPS] = x[j].imag;
        at = (at + 1) % FC_TAPS;
        if (skip > 0) {
            skip--;
            continue;
        }
        if (++phase < FC_STEP)
            continue;
        phase = 0;
        {
            float si = 0.0f, sq = 0.0f;
            for (k = 0; k < FC_TAPS; k++) {
                si += fc_taps[k] * hi[at + k];
                sq += fc_taps[k] * hq[at + k];
            }
            fc_i[kept] = si;
            fc_q[kept] = sq;
        }
        if (++kept == FC_KEEP) {
            if (!fc_new)                /* not when started again meanwhile */
                fc_state = FC_FULL;
            return;
        }
    }
}

static void fc_fft(double *re, double *im)      /* FC_FFT points, in place */
{
    int i, j = 0, k, len;
    double t;

    for (i = 1; i < FC_FFT; i++) {
        for (k = FC_FFT >> 1; j & k; k >>= 1)
            j ^= k;
        j ^= k;
        if (i < j) {
            t = re[i]; re[i] = re[j]; re[j] = t;
            t = im[i]; im[i] = im[j]; im[j] = t;
        }
    }
    for (len = 2; len <= FC_FFT; len <<= 1) {
        double wr = cos(2 * FC_PI / len), wi = -sin(2 * FC_PI / len), cr = 1.0, ci = 0.0;
        for (k = 0; k < len / 2; k++) {
            for (i = k; i < FC_FFT; i += len) {
                double xr = re[i + len / 2] * cr - im[i + len / 2] * ci, xi = re[i + len / 2] * ci + im[i + len / 2] * cr;
                re[i + len / 2] = re[i] - xr; im[i + len / 2] = im[i] - xi;
                re[i] += xr; im[i] += xi;
            }
            t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t;
        }
    }
}

static int fc_compare(const void *a, const void *b)
{
    float x = *(const float *) a, y = *(const float *) b;
    return (x > y) - (x < y);
}

/* The strongest line within +-range of center in samples from .. from + n: its frequency; *db = over the noise */
static double fc_peak(int from, int n, double center, double range, double *db)
{
    static double re[FC_FFT], im[FC_FFT];
    static float level[FC_FFT];
    double hz = mystate.samplerate / FC_STEP / FC_FFT, w, best = 0.0, a, b, c, d;
    double around = range > 300.0 ? range : 300.0;
    int i, count = 0, at = 0, first = (int) ceil((center - around) / hz), last = (int) floor((center + around) / hz);

    memset(re, 0, sizeof re);
    memset(im, 0, sizeof im);
    for (i = 0; i < n; i++) {
        w = 0.5 - 0.5 * cos(2 * FC_PI * (i + 0.5) / n);
        re[i] = fc_i[from + i] * w;
        im[i] = fc_q[from + i] * w;
    }
    fc_fft(re, im);
#define FC_POWER(k) (re[(k) & (FC_FFT - 1)] * re[(k) & (FC_FFT - 1)] + im[(k) & (FC_FFT - 1)] * im[(k) & (FC_FFT - 1)] + 1e-30)
    for (i = first; i <= last; i++) {
        w = FC_POWER(i);
        level[count++] = (float) w;
        if (fabs(i * hz - center) <= range && w > best) {
            best = w;
            at = i;
        }
    }
    qsort(level, count, sizeof level[0], fc_compare);
    *db = 10.0 * log10(best / level[count / 2]);
    a = log(FC_POWER(at - 1)); b = log(FC_POWER(at)); c = log(FC_POWER(at + 1));
    d = a - 2 * b + c;
    if (a > b || c > b || d >= 0.0) {   /* rises to the edge of the range: the signal is outside it */
        *db = 0.0;
        return at * hz;
    }
    return (at + 0.5 * (a - c) / d) * hz;
}

int freq_cal_poll(freq_cal_result *r, int *run)
{
    /* the sidebands are the other way round (iqReversed): what is above the dial is below 0 Hz */
    double side = mystate.iqReversed ? -1.0 : 1.0, center = side * fc_pitch, f, f1, f2, db1, db2;

    if (fc_state != FC_FULL)
        return 0;
    *run = fc_run;
    f = fc_peak(0, FC_KEEP, center, fc_range, &r->db);
    r->offset = (f - center) * side;
    r->status = FREQ_CAL_WEAK;
    if (r->db >= FC_MIN_DB) {
        f1 = fc_peak(0, FC_KEEP / 2, f, 5.0, &db1);
        f2 = fc_peak(FC_KEEP / 2, FC_KEEP / 2, f, 5.0, &db2);
        r->status = db1 >= FC_HALF_DB && db2 >= FC_HALF_DB && fabs(f1 - f2) <= FC_HALF_HZ ? FREQ_CAL_OK : FREQ_CAL_UNSTEADY;
    }
    if (fc_state != FC_FULL || *run != fc_run)  /* stopped or started again meanwhile */
        return 0;
    fc_state = FC_IDLE;
    return 1;
}
