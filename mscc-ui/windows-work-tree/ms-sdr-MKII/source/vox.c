/*
 * VOX in ms-sdr (Ron 2026-12-13; Windows ms-sdr 3.236, Pi ms-sdr 3.233). Same file on both.
 *
 * CMD_VOX 0xD6, 16-bit value = (sub << 8) | byte, on the command socket from the client AND from
 * sdrcore-trans (told apart by the sub code):
 *   client -> here -> trans: 0x01 on / off, 0x02 threshold (-dBFS 0..60), 0x03 hang (10 ms units)
 *   trans -> here:           0x10 key request, 0x11 unkey request
 *   trans -> here -> client: 0x12 mic level (-dBFS 0..60, 60 = floor)
 *   here -> client + trans:  0x13 VOX transmit 1 / 0
 * trans decides from the mic (vox.c in trans); ms-sdr keys with the normal Set_PTT (SWR fault block,
 * TX inhibit), only when nothing else holds transmit, and only unkeys what VOX keyed. Any other
 * Set_PTT (client PTT, foot switch, CAT, SWR fault) takes over: VOX lets go and says so.
 * Client gone (Session_Release): VOX off in trans, so nothing keys with no client watching.
 */
#include "extern.h"
#include "usbavrcmd.h"

#define VOX_SUB_ON           0x01
#define VOX_SUB_THRESHOLD    0x02
#define VOX_SUB_HANG         0x03
#define VOX_SUB_KEY          0x10
#define VOX_SUB_UNKEY        0x11
#define VOX_SUB_LEVEL        0x12
#define VOX_SUB_TX           0x13

static volatile uint8_t g_vox_on = FALSE;
static volatile uint8_t g_vox_keyed = FALSE;   /* VOX keyed the transmitter */
static volatile uint8_t g_vox_in_ptt = FALSE;  /* Set_PTT called from here */

static void vox_tell(uint8_t tx) {
    int v = (VOX_SUB_TX << 8) | (tx ? 1 : 0);
    Gui_send_param(CMD_VOX, v);
    SDRcore_trans_send_param(CMD_VOX, v);
}

static void vox_unkey(const char *why) {
    if (!g_vox_keyed)
        return;
    g_vox_keyed = FALSE;
    if (G_PTT) {
        g_vox_in_ptt = TRUE;
        Set_PTT(FALSE, FALSE);
        g_vox_in_ptt = FALSE;
    }
    vox_tell(FALSE);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] VOX. unkey (%s)\n", line_number++, why);
}

/* Set_PTT (every caller): anyone but VOX keying or unkeying ends the VOX transmit. */
void Vox_ptt_seen(int on_off) {
    (void)on_off;
    if (g_vox_in_ptt || !g_vox_keyed)
        return;
    g_vox_keyed = FALSE;
    vox_tell(FALSE);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] VOX. transmit taken over (PTT %d from client / switch / CAT / SWR)\n",
            line_number++, on_off);
}

/* Command_Interface: CMD_VOX from the client or from trans. */
void Vox_command(uint16_t value) {
    int sub = (value >> 8) & 0xFF;
    int v = value & 0xFF;
    static uint8_t refused_logged = FALSE;

    switch (sub) {
    case VOX_SUB_ON:
    case VOX_SUB_THRESHOLD:
    case VOX_SUB_HANG:
        SDRcore_trans_send_param(CMD_VOX, value);
        if (sub == VOX_SUB_ON) {
            g_vox_on = v ? TRUE : FALSE;
            if (!g_vox_on)
                vox_unkey("VOX off");
        }
        print_time(0);
        fprintf(G_fp_logfile, "[%d] VOX. from client: sub 0x%02X value %d (VOX %s)\n",
                line_number++, sub, v, g_vox_on ? "on" : "off");
        break;

    case VOX_SUB_KEY:
        if (!g_vox_on || g_vox_keyed)
            break;
        if (G_PTT || G_rade_mode) {
            if (!refused_logged) {
                print_time(0);
                fprintf(G_fp_logfile, "[%d] VOX. key request ignored: %s\n", line_number++,
                        G_PTT ? "already transmitting" : "RADE on");
                refused_logged = TRUE;
            }
            break;
        }
        g_vox_in_ptt = TRUE;
        Set_PTT(TRUE, FALSE);
        g_vox_in_ptt = FALSE;
        if (G_PTT) {
            g_vox_keyed = TRUE;
            refused_logged = FALSE;
            vox_tell(TRUE);
            print_time(0);
            fprintf(G_fp_logfile, "[%d] VOX. key\n", line_number++);
        } else if (!refused_logged) {
            print_time(0);
            fprintf(G_fp_logfile, "[%d] VOX. key refused by Set_PTT (SWR fault / TX inhibit)\n", line_number++);
            refused_logged = TRUE;
        }
        break;

    case VOX_SUB_UNKEY:
        vox_unkey("quiet");
        break;

    case VOX_SUB_LEVEL:
        Gui_send_param(CMD_VOX, value);
        break;

    default:
        break;
    }
}

/* Transmit time limit (main.c): VOX held transmit, so switch it off. 1 = it did. */
int Vox_tx_limit(void) {
    if (!g_vox_keyed)
        return 0;
    vox_unkey("transmit time limit");
    g_vox_on = FALSE;
    SDRcore_trans_send_param(CMD_VOX, (VOX_SUB_ON << 8) | 0);
    return 1;
}

/* Session_Release: the client is gone. */
void Vox_session_release(void) {
    vox_unkey("client gone");
    if (g_vox_on) {
        g_vox_on = FALSE;
        SDRcore_trans_send_param(CMD_VOX, (VOX_SUB_ON << 8) | 0);
        print_time(0);
        fprintf(G_fp_logfile, "[%d] VOX. off (client gone)\n", line_number++);
    }
}
