/* FREQ CAL: measures the frequency of a steady carrier in about 4.5 seconds. See freq_cal.c */
#ifndef FREQ_CAL_H
#define FREQ_CAL_H

/* what ms-sdr is told */
#define FREQ_CAL_OK         1
#define FREQ_CAL_WEAK       2           /* no signal that stands out from the noise */
#define FREQ_CAL_UNSTEADY   3           /* a signal, but not a steady carrier */

typedef struct {
    int status;
    double offset;                      /* Hz: carrier above (+) or below (-) where it should be */
    double db;                          /* carrier over the noise, dB */
} freq_cal_result;

/* CMD_SET_CALIBRATION_START from ms-sdr 3.251 (Pi) / 3.254 (Windows): top bit set (a frequency from an older
 * ms-sdr never has it), run number (4 bits), search range +- Hz (12 bits), pitch of the carrier in Hz (12 bits) */
#define FREQ_CAL_REQUEST(v)     (((v) & 0x80000000u) != 0)
#define FREQ_CAL_RUN(v)         ((int) ((v) >> 24 & 15))
#define FREQ_CAL_RANGE(v)       ((int) ((v) >> 12 & 4095))
#define FREQ_CAL_PITCH(v)       ((int) ((v) & 4095))

void freq_cal_start(int run, int range, int pitch);
void freq_cal_stop(void);
/* Audio callback, after the shift to 0 Hz: only filters and stores. */
void freq_cal_samples(const sp_cplx *x, int n);
/* 1 = a run has ended: result and run number. Does the calculation, so never from the audio callback. */
int freq_cal_poll(freq_cal_result *r, int *run);
#endif
