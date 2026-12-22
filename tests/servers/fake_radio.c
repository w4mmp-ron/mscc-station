/* Stands in for usbcmd.c: no USB code is linked, so these tests cannot reach a radio. */
#include "extern.h"
#include "usbavrcmd.h"
#include "SRDLL.h"
volatile int fake_ptt, fake_ptt_calls, fake_footswitch;
/* H3: 1 = USB fails until srReopen; fake_radio_off = srReopen fails too. fake_refuse = one opcode fails. */
volatile int fake_usb_down, fake_radio_off, fake_refuse = -1, fake_reopens, fake_sent[256];
BOOL srReopen(void) { fake_reopens++; if (fake_radio_off) return FALSE; fake_usb_down = 0; return TRUE; }
void *srUsbHandle = (void *)1;
int srUsbTimeout = 500;
int usbControlMsgIN(int cmd, int value, int index, char *buffer, int buflen)
{
    (void)value; (void)index;
    if (fake_usb_down || cmd == fake_refuse) return -1;
    memset(buffer, 0, (size_t)buflen);
    if (cmd == CMD_GET_PTT) { buffer[0] = (char)fake_footswitch; return 1; }
    return buflen;
}
int usbControlMsgOUT(int cmd, int value, int index, char *buffer, int buflen)
{ (void)value; (void)index; (void)buffer; if (fake_usb_down || cmd == fake_refuse) return -1; fake_sent[cmd & 0xff]++; return buflen; }
void *srOpen(int v, int p, const TCHAR *a, const TCHAR *b, const TCHAR *c, int n, int *status)
{ (void)v; (void)p; (void)a; (void)b; (void)c; (void)n; if (status) *status = 1; return srUsbHandle; }
void srClose(void) {}
BOOL srGetVersion(int *major, int *minor) { *major = 3; *minor = 99; return TRUE; }
BOOL srSetPTTGetCWInp(int ptt, int *key)
{ if (fake_usb_down) return FALSE; fake_ptt = ptt; fake_ptt_calls++; if (key) *key = 0; return TRUE; }
BOOL srSetFreq(double f, int a) { (void)f; (void)a; if (fake_usb_down) return FALSE; fake_sent[CMD_SET_FREQ]++; return TRUE; }
BOOL srSetTxFreq(double f) { (void)f; if (fake_usb_down) return FALSE; fake_sent[CMD_SET_RADIO_TX_FREQ]++; return TRUE; }
BOOL srGetFreq(double *f) { if (f) *f = 14.0; return TRUE; }
