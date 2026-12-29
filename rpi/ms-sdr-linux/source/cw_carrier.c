/*
 * cw-carrier (2026-11-20, separate cw-carrier repo): the radio (Black Pill 3.90+, or a PSoC
 * radio with the cw-carrier firmware, see below) plays a
 * stored 1 ms CW carrier block, so sdrcore-trans need not stream to the radio while
 * receiving or in CW, and sdrcore-recv stops receive during voice / digital transmit.
 * For a Pi Zero 2 W, whose USB loses receive when both streams run.
 *
 * mscc.ini CW_CARRIER=1 turns it on (default 0 = everything as before). At startup ms-sdr
 * asks the radio (CMD_SET_CW_CARRIER 0x15 IN, 1 byte, bit 0 = feature present); only then
 * does it send 0x15 value 1 to trans and recv.
 *
 * trans sends the block here as [0x15][384 bytes] (96 int16 I/Q frames); ms-sdr writes it
 * to the radio in 6 pieces of 64 bytes (0x15 OUT, wValue = piece 0..5, piece 5 makes it
 * active), reads the status back (bit 1 = block active) and answers trans 0x15 value 2.
 * Every 5 s in CW it checks the radio still has a block (a radio reset clears it) and
 * re-arms trans if not. Stop_all clears the radio's block (0x15 OUT, wValue 0xFF, no data),
 * so the key can't send RF with the servers down.
 */
#include "extern.h"
#include "usbavrcmd.h"
#include <string.h>

#define CWC_BLOCK_BYTES   384
#define CWC_PIECE_BYTES   64
#define CWC_PIECES        6
#define CWC_CHECK_SECONDS 5

/* PSoC radios (3.249, Ron 2026-12-29): only with the firmware from radio-psoc-firmware/cw-carrier. The radio is
 * asked, but the old PSoC firmware with the carrier (2026-12-05 to 12-26: 1.238 - 1.249, 3.247 - 3.253,
 * 4.248 - 4.254, 5.155 - 5.161, 2.157 - 2.163) says yes too and could hang the radio's USB. So the number must
 * also be one of the cw-carrier folder: Proficio / Ultimus 220 - 235, Geminus 21 - 99. */
#define CWC_PSOC_MINOR_MIN    220
#define CWC_PSOC_MINOR_MAX    235
#define CWC_GEMINUS_MINOR_MIN 21
#define CWC_GEMINUS_MINOR_MAX 99

static int psoc_carrier_firmware(void) {
    if (G_firmware_type != FIRMWARE_TYPE_PSOC) {
        return 0;
    }
    if (G_major_version == FIRMWARE_MAJOR_GEMINUS_MKII || G_major_version == FIRMWARE_MAJOR_GEMINUS_LEGACY) {
        return G_minor_version >= CWC_GEMINUS_MINOR_MIN && G_minor_version <= CWC_GEMINUS_MINOR_MAX;
    }
    return G_minor_version >= CWC_PSOC_MINOR_MIN && G_minor_version <= CWC_PSOC_MINOR_MAX;
}

uint8_t G_cw_carrier_ini = FALSE;   /* mscc.ini CW_CARRIER= : 0 off, 1 CW mode only, 2 all modes */
uint8_t G_cw_carrier_ok = FALSE;    /* option on and the radio has the feature */

/* 3.233 (Ron 2026-12-13, Windows 3.237): CW_CARRIER=1 = the feature runs in CW only. ms-sdr turns trans on
 * when the mode becomes CW and off when it leaves CW; recv (which only stops receive during
 * voice / digital transmit) is left off. Outside CW everything is as with CW_CARRIER=0 (on
 * Windows, stopping the full-duplex stream had jammed Ron's USB mic at full scale).
 * CW_CARRIER=2 = the old all-modes behaviour, for the Pi Zero 2 W (USB can't run both streams). */
static int g_trans_on = -1, g_recv_on = -1;

void Cw_carrier_mode(char mode) {
    int trans_on, recv_on;

    if (!G_cw_carrier_ok) {
        return;
    }
    trans_on = (G_cw_carrier_ini == 2 || mode == 'C') ? 1 : 0;
    recv_on = (G_cw_carrier_ini == 2) ? 1 : 0;
    if (trans_on != g_trans_on) {
        SDRcore_trans_send_param(CMD_SET_CW_CARRIER, (uint8_t) trans_on);
        g_trans_on = trans_on;
    }
    if (recv_on != g_recv_on) {
        SDRcore_recv_send_param(CMD_SET_CW_CARRIER, (uint8_t) recv_on);
        g_recv_on = recv_on;
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Cw_carrier_mode. mode %c: trans %s, recv %s (CW_CARRIER=%d)\n",
            line_number++, mode, trans_on ? "on" : "off", recv_on ? "on" : "off", (int) G_cw_carrier_ini);
}

static int radio_status(void) {
    unsigned char b = 0;
    int r = usbControlMsgIN(CMD_SET_CW_CARRIER, 0, 0, (char *)&b, 1);
    return (r == 1) ? (int)b : -1;
}

/* 3.249 (Ron 2026-12-29): only on a Pi Zero 2 W. Every other computer copes with both USB streams,
 * so CW_CARRIER in mscc.ini is ignored there. Model text: "Raspberry Pi Zero 2 W Rev 1.0". */
const char *G_cw_carrier_model_file = "/proc/device-tree/model";   /* the tests use their own file */

static int is_pi_zero2(void) {
    char model[80] = { 0 };
    FILE *fp = fopen(G_cw_carrier_model_file, "r");

    if (fp == NULL) {
        return 0;
    }
    (void) !fread(model, 1, sizeof(model) - 1, fp);
    fclose(fp);
    return strstr(model, "Raspberry Pi Zero 2") != NULL;
}

void Cw_carrier_startup(void) {
    int st;

    if (!G_cw_carrier_ini) {
        return;
    }
    if (!is_pi_zero2()) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Cw_carrier_startup. CW_CARRIER is set but this is not a Pi Zero 2 W: off\n",
                line_number++);
        return;
    }
    if (G_firmware_type != FIRMWARE_TYPE_STM32 && !psoc_carrier_firmware()) {      /* not asked, never used */
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Cw_carrier_startup. CW_CARRIER is set but PSoC firmware %d.%d is not a cw-carrier version: off\n",
                line_number++, G_major_version, G_minor_version);
        return;
    }
    st = radio_status();
    if (st < 0 || (st & 0x01) == 0) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Cw_carrier_startup. radio has no stored CW carrier (status %d): off\n",
                line_number++, st);
        return;
    }
    G_cw_carrier_ok = TRUE;
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Cw_carrier_startup. ON (radio status %d, CW_CARRIER=%d)\n",
            line_number++, st, (int) G_cw_carrier_ini);
    g_trans_on = -1;   /* 3.233: tell both servers the state for the current mode */
    g_recv_on = -1;
    Cw_carrier_mode(G_mode);
}

/* Command_Interface: [0x15][384 bytes] from trans. */
void Cw_carrier_block(const char *msg, int len) {
    static int logged_ok = 0;
    int i, r, st;

    if (!G_cw_carrier_ok) {
        return;
    }
    if (len != 1 + CWC_BLOCK_BYTES) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Cw_carrier_block. wrong length %d (want %d), ignored\n",
                line_number++, len, 1 + CWC_BLOCK_BYTES);
        return;
    }
    for (i = 0; i < CWC_PIECES; i++) {
        r = usbControlMsgOUT(CMD_SET_CW_CARRIER, i, 0, (char *)&msg[1 + i * CWC_PIECE_BYTES], CWC_PIECE_BYTES);
        if (r != CWC_PIECE_BYTES) {
            print_time(0);
            fprintf(G_fp_logfile, "[%d] Cw_carrier_block. piece %d to the radio FAILED (%d)\n",
                    line_number++, i, r);
            return;
        }
    }
    st = radio_status();
    if (st < 0 || (st & 0x02) == 0) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Cw_carrier_block. radio status %d after the block: not active\n",
                line_number++, st);
        return;
    }
    SDRcore_trans_send_param(CMD_SET_CW_CARRIER, 2);
    if (!logged_ok) {
        logged_ok = 1;
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Cw_carrier_block. block in the radio (first one; later ones not logged)\n",
                line_number++);
    }
}

/* Flusher_thread, once a second. */
void Cw_carrier_tick(void) {
    static int seconds = 0;
    int st;

    if (!G_cw_carrier_ok || G_mode != 'C') {
        seconds = 0;
        return;
    }
    if (++seconds < CWC_CHECK_SECONDS) {
        return;
    }
    seconds = 0;
    st = radio_status();
    if (st >= 0 && (st & 0x02) == 0) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Cw_carrier_tick. radio has no block in CW: trans re-armed\n",
                line_number++);
        SDRcore_trans_send_param(CMD_SET_CW_CARRIER, 1);
    }
}

/* Stop_all: no servers = no stored carrier in the radio. */
void Cw_carrier_stop(void) {
    if (!G_cw_carrier_ok) {
        return;
    }
    (void)usbControlMsgOUT(CMD_SET_CW_CARRIER, 0xFF, 0, NULL, 0);
    G_cw_carrier_ok = FALSE;
    g_trans_on = -1;
    g_recv_on = -1;
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Cw_carrier_stop. radio's stored carrier cleared\n", line_number++);
}
