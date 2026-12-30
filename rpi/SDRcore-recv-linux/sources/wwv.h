/* WWV time: decodes the 100 Hz time code of WWV while recv is in AM on a WWV frequency. See wwv.c */
#ifndef WWV_H
#define WWV_H

typedef struct {
    int locked;                 /* 1 = sure of time and date */
    const char *reason;         /* when not locked */
    double first_utc;           /* UTC (Unix seconds) of the start of the first minute */
    double first_at;            /* where that is in the recording, seconds (can be negative) */
    double second_len;          /* length of a WWV second on the sound card's clock */
    double sync, time, date;    /* lead over the next best answer; 8 is needed for each */
} wwv_result;

/* Audio callback: call once per block; 1 = collecting, then call wwv_sample() for every sample. */
int wwv_block(int am_mode);
void wwv_sample(double af);
/* Audio callback, before the block: the sound system lost radio sound, so the seconds collected so far do not line up. */
void wwv_sound_lost(void);

void *WWV_thread(void *arg);
void Send_wwv_time(int value);                  /* udp_thread.c */

/* UTC (Unix seconds) sent by WWV at t seconds from the start of the recording */
double wwv_utc_at(const wwv_result *r, double t);
/* Decodes what was collected so far. Returns seconds used, 0 = too little. *end_ms = age of the collection. */
int wwv_decode_collected(wwv_result *r, unsigned *generation, long *end_ms);
/* For the tests: a whole recording (samples per second must be a multiple of 1000). 0 = no memory. */
int wwv_decode_audio(const float *x, int n, int rate, wwv_result *r);

extern unsigned long (*wwv_clock_ms)(void);     /* the tests put their own clock here */
extern void (*wwv_send)(int value);             /* and see here what the client is sent */
#endif
