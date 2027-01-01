/* Remote Phones: both servers must send the same level (Windows was 8 dB louder until 2026-12-31). */
#include "remote_phones.c"

/* what the file needs from the rest of the receiver */
FILE *G_fp_logfile;
int line_number;
char *My_getenv(char *name) { (void)name; return NULL; }
#ifdef print_time
void print_time_impl(void) { }
#else
void print_time(void) { }
#endif

int main(void)
{
    float in[8 * 2];
    int i, bad = 0, n = 0;
    static const struct { float in; int out; } t[] = { { 1.0f, 12000 }, { 0.5f, 6000 }, { -1.0f, -12000 }, { 3.0f, 12000 } };

    g_enabled = 1;
    for (n = 0; n < 4; n++) {
        int16_t got[16];
        int k, ok;
        for (i = 0; i < 16; i++) in[i] = t[n].in;
        remote_phones_feed(in, 8);
        k = ring_read(got, 16);
        ok = k == 4;
        for (i = 0; i < k; i++) ok = ok && got[i] == t[n].out;
        if (!ok) bad++;
        printf("  %s  sound %.1f goes out as %d (want %d)\n", ok ? "ok  " : "FAIL", t[n].in, k ? got[0] : 0, t[n].out);
    }
    printf("Remote Phones level: %d checks, %d failed\n", n, bad);
    return bad != 0;
}
