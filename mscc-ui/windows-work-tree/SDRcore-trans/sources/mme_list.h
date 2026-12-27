/* 2026-12-27: the Windows (MME) sound devices, in order, as one text. PortAudio keeps the device
 * NUMBERS from Pa_Initialize; Windows renumbers them when a device comes or goes, or when the
 * default device changes. A text that differs from the one taken at Pa_Initialize = the numbers
 * are no longer right (Ron: Phones played into CABLE-C). */
#ifndef MME_LIST_H
#define MME_LIST_H
#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#pragma comment(lib, "winmm.lib")
#define MME_LIST_LEN 8192

#ifdef MME_LIST_TEST
extern void mme_list(char *out);        /* tests/servers/test_win_audio.c */
#else
static void mme_list(char *out) {
    UINT i, n;
    size_t used = 0;
    out[0] = '\0';
    n = waveInGetNumDevs();
    for (i = 0; i < n && used + MAXPNAMELEN + 2 < MME_LIST_LEN; i++) {
        WAVEINCAPSA c;
        memset(&c, 0, sizeof(c));
        waveInGetDevCapsA(i, &c, sizeof(c));
        used += (size_t)sprintf(out + used, "i%s\n", c.szPname);
    }
    n = waveOutGetNumDevs();
    for (i = 0; i < n && used + MAXPNAMELEN + 2 < MME_LIST_LEN; i++) {
        WAVEOUTCAPSA c;
        memset(&c, 0, sizeof(c));
        waveOutGetDevCapsA(i, &c, sizeof(c));
        used += (size_t)sprintf(out + used, "o%s\n", c.szPname);
    }
}
#endif
#endif
