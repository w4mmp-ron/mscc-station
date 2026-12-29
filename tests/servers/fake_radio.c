/* Stands in for usbcmd.c: no USB code is linked, so these tests cannot reach a radio. */
#include "extern.h"
#include "usbavrcmd.h"
#include "SRDLL.h"
volatile int fake_ptt, fake_ptt_calls, fake_footswitch;
/* H3: 1 = USB fails until srReopen; fake_radio_off = srReopen fails too. fake_refuse = one opcode fails. */
volatile int fake_usb_down, fake_radio_off, fake_refuse = -1, fake_reopens, fake_sent[256];
/* Amplifier calibration store (0xC8 types 8 / 9), on when fake_qro = 1. */
volatile int fake_qro, fake_qro_mask, fake_qro_value[12], fake_qro_asked;
BOOL srReopen(void) { fake_reopens++; if (fake_radio_off) return FALSE; fake_usb_down = 0; return TRUE; }
/* Stored CW carrier: status byte of 0x15 (bit 0 = the radio has it). */
volatile int fake_carrier, fake_carrier_asked;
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
    if (cmd == CMD_SET_CW_CARRIER) { fake_carrier_asked++; if (fake_carrier < 0) return fake_carrier; buffer[0] = (char)fake_carrier; return 1; }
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
  fake_sent[cmd & 0xff]++; return buflen; }
void *srOpen(int v, int p, const TCHAR *a, const TCHAR *b, const TCHAR *c, int n, int *status)
{ (void)v; (void)p; (void)a; (void)b; (void)c; (void)n; if (status) *status = 1; return srUsbHandle; }
void srClose(void) {}
BOOL srGetVersion(int *major, int *minor) { *major = 3; *minor = 99; return TRUE; }
BOOL srSetPTTGetCWInp(int ptt, int *key)
{ if (fake_usb_down) return FALSE; fake_ptt = ptt; fake_ptt_calls++; if (key) *key = 0; return TRUE; }
BOOL srSetFreq(double f, int a) { (void)f; (void)a; if (fake_usb_down) return FALSE; fake_sent[CMD_SET_FREQ]++; return TRUE; }
BOOL srSetTxFreq(double f) { (void)f; if (fake_usb_down) return FALSE; fake_sent[CMD_SET_RADIO_TX_FREQ]++; return TRUE; }
BOOL srGetFreq(double *f) { if (f) *f = 14.0; return TRUE; }
