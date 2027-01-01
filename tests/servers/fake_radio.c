/* Stands in for usbcmd.c: no USB code is linked, so these tests cannot reach a radio. */
#include "extern.h"
#include "usbavrcmd.h"
#include "SRDLL.h"
volatile int fake_ptt, fake_ptt_calls, fake_footswitch;
/* H3: 1 = USB fails until srReopen; fake_radio_off = srReopen fails too. fake_refuse = one opcode fails. */
volatile int fake_usb_down, fake_radio_off, fake_refuse = -1, fake_reopens, fake_sent[256];
/* Amplifier calibration store (0xC8 types 8 / 9), on when fake_qro = 1. */
volatile int fake_qro, fake_qro_mask, fake_qro_value[12], fake_qro_asked;
/* Frequency correction. The first fake_ppm_late decimal parts are taken before they have arrived, as in the PSoC
 * firmware: the radio then stores the value it got before. -1 = never taken. */
volatile int fake_ppm_int, fake_ppm_dec, fake_ppm_late, fake_ppm_sets;
static volatile int fake_ppm_in_int, fake_ppm_in_dec;
/* Last receive frequency sent to the radio (LO, Hz), and what the radio really makes of it (before the crystal's error).
 * A new correction makes the PSoC firmware tune 100 Hz too high once and then back. In CW it does each of these steps,
 * and uses the correction, only when the frequency changes (seen on a radio, 2026-12-30). */
volatile long fake_lo, fake_real_lo;
static volatile int fake_bump, fake_cw;
void (*fake_on_lo)(void);      /* called just before the receive frequency changes */
static void fake_tune(void)
{
    long hz = fake_lo + (fake_bump == 1 ? 100 : 0);
    fake_real_lo = hz - (long)(hz / 1e6 * (fake_ppm_int * 100 + fake_ppm_dec) / 100);
    fake_bump = fake_bump == 1 ? 2 : 0;
}
static void fake_run(void) { if (!fake_cw) do fake_tune(); while (fake_bump); }
void fake_radio_ppm(int ppm) { fake_ppm_int = ppm / 100; fake_ppm_dec = ppm % 100; fake_bump = 0; fake_tune(); }
BOOL srReopen(void) { fake_reopens++; if (fake_radio_off) return FALSE; fake_usb_down = 0; return TRUE; }
void *srUsbHandle = (void *)1;
int srUsbTimeout = 500;
int usbControlMsgIN(int cmd, int value, int index, char *buffer, int buflen)
{
    int v, type = value >> 8, band = value & 0xff;
    (void)index;
    if (fake_usb_down || cmd == fake_refuse) return -1;
    memset(buffer, 0, (size_t)buflen);
    if (cmd == 0xC8 && (type == 8 || type == 9)) {
        fake_qro_asked++;
        if (!fake_qro) return -1;
        v = type == 9 ? fake_qro_mask : fake_qro_value[band];
        buffer[0] = (char)(v & 0xff); buffer[1] = (char)((v >> 8) & 0xff);
        return 2;
    }
    if (cmd == CMD_GET_PPM_INT || cmd == CMD_GET_PPM_DEC) {
        short p = (short)(cmd == CMD_GET_PPM_INT ? fake_ppm_int : fake_ppm_dec);
        memcpy(buffer, &p, 2); return 2;
    }
    if (cmd == CMD_GET_PTT) { buffer[0] = (char)fake_footswitch; return 1; }
    return buflen;
}
int usbControlMsgOUT(int cmd, int value, int index, char *buffer, int buflen)
{ (void)index; if (fake_usb_down || cmd == fake_refuse) return -1;
  if (cmd == 0xC8 && (value >> 8) == 8) {
      fake_qro_asked++;
      if (!fake_qro) return -1;
      fake_qro_value[value & 0xff] = (short)((unsigned char)buffer[0] | (unsigned char)buffer[1] << 8);
      fake_qro_mask |= 1 << (value & 0xff);
  }
  if (cmd == CMD_SET_XTAL_INT) fake_ppm_in_int = (signed char)buffer[0];
  if (cmd == CMD_SET_XTAL_DEC) {
      int old = fake_ppm_in_dec;
      fake_ppm_in_dec = (signed char)buffer[0]; fake_ppm_int = fake_ppm_in_int; fake_ppm_sets++;
      fake_ppm_dec = fake_ppm_late ? old : fake_ppm_in_dec;
      if (fake_ppm_late < 0) fake_ppm_in_dec = old; else if (fake_ppm_late) fake_ppm_late--;
      fake_bump = 1; fake_run();
  }
  if (cmd == SET_CW_MODE) { fake_cw = buffer[0] == 'C'; fake_run(); }
  fake_sent[cmd & 0xff]++; return buflen; }
void *srOpen(int v, int p, const TCHAR *a, const TCHAR *b, const TCHAR *c, int n, int *status)
{ (void)v; (void)p; (void)a; (void)b; (void)c; (void)n; if (status) *status = 1; return srUsbHandle; }
void srClose(void) {}
BOOL srGetVersion(int *major, int *minor) { *major = 3; *minor = 99; return TRUE; }
BOOL srSetPTTGetCWInp(int ptt, int *key)
{ if (fake_usb_down) return FALSE; fake_ptt = ptt; fake_ptt_calls++; if (key) *key = 0; return TRUE; }
BOOL srSetFreq(double f, int a)
{ long lo = (long)(f < 1000 ? f * 1e6 + 0.5 : f + 0.5); (void)a; if (fake_usb_down) return FALSE; if (lo != fake_lo) { if (fake_on_lo) fake_on_lo(); fake_lo = lo; fake_tune(); fake_run(); } fake_sent[CMD_SET_FREQ]++; return TRUE; }
BOOL srSetTxFreq(double f) { (void)f; if (fake_usb_down) return FALSE; fake_sent[CMD_SET_RADIO_TX_FREQ]++; return TRUE; }
BOOL srGetFreq(double *f) { if (f) *f = 14.0; return TRUE; }
