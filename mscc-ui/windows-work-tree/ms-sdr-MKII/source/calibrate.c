#define _CRT_SECURE_NO_WARNINGS 1
#include <math.h>

#include<string.h> //memset
#include<stdlib.h> //exit(0);

#include <stdio.h>


#include "usbavrcmd.h"
#include "extern.h"
#include "safe_file.h"
#include "version.h"


int G_Calibration_temperature = 0;
uint8_t G_Calibration_reset = FALSE;
INT32 delta = 0;


uint8_t G_Standard_Carrier_number = 0;

static ULONGLONG Cal_Now_Ms(void) {
    return GetTickCount64();
}

/* FREQ CAL (AUTO, CHECK): recv measures the carrier in one go, about 4.5 s (its freq_cal.c). */
enum { CAL_OFF, CAL_AUTO, CAL_CHECK };
static volatile int cal_running = CAL_OFF;
static pthread_mutex_t cal_lock = PTHREAD_MUTEX_INITIALIZER;    /* an answer and the time limit can come together */
static ULONGLONG cal_since = 0;
static int cal_run = 0;                 /* number of the run, to know its answer */
static uint32_t cal_freq = 0;
static int cal_new_known = FALSE;       /* the last CHECK can be stored: */
static int cal_new_ppm = 0;             /* the correction it asks for */
static int cal_new_delta = 0;
int G_cal_time_limit = 10000;           /* ms without an answer from recv */
#define CAL_PPM_BELIEVED 6000           /* 60 ppm: no crystal is further off, so the station is */

/* 3.253 (2026-12-29): the frequency correction in the radio, in hundredths of a ppm. */
uint8_t G_cal_no_rit = FALSE;           /* a calibration is on: RIT is left out (freq_queue.c) */
int G_cal_manual_ppm = 0;               /* MANUAL: shift done here, the radio is written on ACCEPT only */
static uint8_t cal_manual = FALSE;      /* MANUAL is on */
static int cal_manual_base = 0;         /* the radio's correction when MANUAL started */
#define CAL_PPM_LIMIT 12700             /* the radio keeps the whole ppm in a signed byte */

/* The correction the radio applies now. */
static int Radio_get_ppm(int *ppm) {
    INT16 int_part = 0;
    INT16 dec_part = 0;

    if (Radio_lost())
        return FALSE;
    if (usbControlMsgIN(CMD_GET_PPM_INT, 0xA55A, 0, (char*) &int_part, sizeof (int_part)) < (int) sizeof (int_part) ||
            usbControlMsgIN(CMD_GET_PPM_DEC, 0xA55A, 0, (char*) &dec_part, sizeof (dec_part)) < (int) sizeof (dec_part))
        return FALSE;
    if (int_part < -128 || int_part > 127 || dec_part < -99 || dec_part > 99)
        return FALSE;
    *ppm = int_part * 100 + dec_part;
    return TRUE;
}

/* A calibration starts from what the radio applies, not from freq_cal.ini: the file can be from
 * another radio or an older run. */
static void Cal_start_from_radio(void) {
    int ppm = 0;

    if (Radio_get_ppm(&ppm)) {
        G_int = (INT8) (ppm / 100);
        G_dec = (INT8) (ppm % 100);
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Cal_start_from_radio. G_int: %d, G_dec: %d\n", line_number++, G_int, G_dec);
}

/* The correction in use, to the client (hundredths of a ppm). */
static void Cal_report_ppm(void) {
    Gui_send_param(CMD_SET_CAL_SET_FINE, G_int * 100 + G_dec + G_cal_manual_ppm);
}

uint8_t previous_mode_number;
char previous_mode = 'N';
uint32_t previous_freq;

//const char *homedir;

int Init_PPM() {
    int status = 1;
    FILE *fp_User_ini;
    char file_name[PATH_MAX] = {0};
    char init_record[300];
    int mynumber;

    struct {
        char * Int_ppm;
        char * Dec_ppm;
        char * Delta;
        char * Calibration_temperature;
    } device_record;

    print_time(1);
    fprintf(G_fp_logfile, "[%d] Init_PPM. \n", line_number++);
    if ((homedir = My_getenv("HOME")) != NULL) {

        print_time(0);
        fprintf(G_fp_logfile, "[%d] Init_PPM. Default Path: %s\n", line_number++, homedir);
        strcpy(file_name, homedir);
        strcat(file_name, "/freq_cal.ini");
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Init_PPM. freq_cal.ini Path: %s\n", line_number++, file_name);
        fp_User_ini = fopen(file_name, "r");
        if (fp_User_ini != NULL) {
            while (fgets(init_record, sizeof (init_record), fp_User_ini) != NULL) {
                device_record.Int_ppm = strstr(init_record, "PPM_INT");
                if (device_record.Int_ppm != NULL) {
                    mynumber = atoi((device_record.Int_ppm + sizeof ("PPM_INT")));
                    G_int = mynumber;
                    print_time(0);
                    fprintf(G_fp_logfile, "[%d] Init_PPM. PPM_INT: %d\n", line_number++, G_int);
                }
                device_record.Dec_ppm = strstr(init_record, "PPM_DEC");
                if (device_record.Dec_ppm != NULL) {
                    mynumber = atoi((device_record.Dec_ppm + sizeof ("PPM_DEC")));
                    G_dec = mynumber;
                    print_time(0);
                    fprintf(G_fp_logfile, "[%d] Init_PPM. PPM_DEC: %d\n", line_number++, G_dec);
                }
                device_record.Delta = strstr(init_record, "DELTA");
                if (device_record.Delta != NULL) {
                    mynumber = atoi((device_record.Delta + sizeof ("DELTA")));
                    delta = mynumber;
                    print_time(0);
                    fprintf(G_fp_logfile, "[%d] Init_PPM. Delta: %d\n", line_number++, delta);

                }
                device_record.Calibration_temperature = strstr(init_record, "CALIBRATION_TEMPERATURE");
                if (device_record.Calibration_temperature != NULL) {
                    mynumber = atoi((device_record.Calibration_temperature + sizeof ("CALIBRATION_TEMPERATURE")));
                    G_Calibration_temperature = mynumber;
                    print_time(0);
                    fprintf(G_fp_logfile, "[%d] Init_PPM. G_Calibration_temperature: %d\n", line_number++, G_Calibration_temperature);
                }
            }
            fclose(fp_User_ini);
        } else {
            print_time(0);
            fprintf(G_fp_logfile, "[%d] Init_PPM. Open file failed\n", line_number++);
            status = 0;
        }
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Init_PPM. Finished\n", line_number++);
    return status;
}

int Update_PPM_ini(int int_part, int dec_part, int delta) {
    int status = 0;
    FILE *fp_User_ini;
    int r = 0;
    INT32 iVersion = 0;
    char file_name[PATH_MAX] = {0};

    print_time(0);
    fprintf(G_fp_logfile, "[%d] Update_PPM_ini. \n", line_number++);
    r = usbControlMsgIN(CMD_GET_TRANSCEIVER_TEMP, 0xA55A, 0, (char*) &iVersion, sizeof (iVersion));
    G_Calibration_temperature = iVersion;
    if ((homedir = My_getenv("HOME")) != NULL) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Update_PPM_ini. Default Path: %s\n", line_number++, homedir);
        strcpy(file_name, homedir);
        strcat(file_name, "/freq_cal.ini");
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Update_PPM_ini. freq_cal.ini Path: %s\n", line_number++, file_name);
        fp_User_ini = Safe_open(file_name);
        if (fp_User_ini != NULL) {
            fprintf(fp_User_ini, "PPM_INT=%d,PPM_DEC=%d,DELTA=%d;\n", int_part, dec_part, delta);
            fprintf(fp_User_ini, "CALIBRATION_TEMPERATURE=%d;\n", G_Calibration_temperature);
            Safe_close(fp_User_ini, file_name);
        } else {
            print_time(0);
            fprintf(G_fp_logfile, "[%d] Update_PPM_ini. Update Failed . File Open FAILED\n", line_number++);
        }
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Update_PPM_ini. Finished.\n", line_number++);
    return status;
}

int Delete_PPM_ini() {
    int status = 0;
    FILE *fp_freq_cal_ini;
    char file_name[PATH_MAX] = {0};

    print_time(1);
    fprintf(G_fp_logfile, "[%d] Delete_PPM_ini. \n", line_number++);
    if ((homedir = My_getenv("HOME")) != NULL) {
        strcpy(file_name, homedir);
        strcat(file_name, "/freq_cal.ini");
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Delete_PPM_ini. freq_cal.ini Path: %s\n", line_number++, file_name);
        fp_freq_cal_ini = fopen(file_name, "r");
        if (fp_freq_cal_ini != NULL) {
            fclose(fp_freq_cal_ini);
            remove(file_name);
        } else {
            print_time(0);
            fprintf(G_fp_logfile, "[%d] Delete_PPM_ini. Delete freq_cal.ini FAILED.\n", line_number++);
            status = 0;
        }
    }
    return status;
}

int Create_PPM_ini() {
    int status = 0;
    FILE *fp_freq_cal_ini;
    char file_name[PATH_MAX] = {0};
    //uint8_t count = 0;
    int int_part = 0;
    int dec_part = 0;
    int calibration_temperature = 40;

    print_time(1);
    fprintf(G_fp_logfile, "[%d] Create_PPM_ini. \n", line_number++);
    if ((homedir = My_getenv("HOME")) != NULL) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Create_PPM_ini. Default Path: %s\n", line_number++, homedir);
        strcpy(file_name, homedir);
        strcat(file_name, "/freq_cal.ini");
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Create_PPM_ini. freq_cal.ini Path: %s\n", line_number++, file_name);
        switch (G_pcb_version) {
            case PROFICIO_1:
                int_part = -23;
                dec_part = -50;
                break;
            case PROFICIO_C:
                int_part = -22;
                dec_part = -50;
                break;
            case PROFICIO_4:
                int_part = -29;
                dec_part = -80;
                break;
            case PROFICIO_5:
                int_part = 22;
                dec_part = 10;
                break;
            case GEMINUS:
                int_part = -14;
                dec_part = -80;
                break;
            case MAGNIS_DUO:
                int_part = 25;
                dec_part = 80;
                break;
            case ULTIMUS:
                int_part = 29;
                dec_part = 30;
                break;
            case PROFICIO_B:
                int_part = 28;
                dec_part = 50;
                break;
            case PROFICIO_MKII:
                int_part = -21;
                dec_part = -50;
                break;
            default:
                int_part = -21;
                dec_part = -50;
                break;
        }
        fp_freq_cal_ini = fopen(file_name, "r");
        if (fp_freq_cal_ini == NULL) {
            fp_freq_cal_ini = Safe_open(file_name);
            if (fp_freq_cal_ini != NULL) {
                fprintf(fp_freq_cal_ini, "PPM_INT=%d,PPM_DEC=%d,DELTA=%d;\n", int_part, dec_part, 0);
                fprintf(fp_freq_cal_ini, "CALIBRATION_TEMPERATURE=%d;", calibration_temperature);
                Safe_close(fp_freq_cal_ini, file_name);
                G_int = int_part;
                G_dec = dec_part;
                print_time(0);
                fprintf(G_fp_logfile, "[%d] Create_PPM_ini. Updated freq_cal.ini for Tranceiver type: %d, G_int: %d, G_dec: %d\n",
                        line_number++, G_pcb_version, G_int, G_dec);
            } else {
                print_time(0);
                fprintf(G_fp_logfile, "[%d] Create_PPM_ini. Create freq_cal.ini FAILED.\n", line_number++);
                status = 0;
            }
        } else {
            print_time(0);
            fprintf(G_fp_logfile, "[%d] Create_PPM_ini. freq_cal.ini exists. Not creating file. \n", line_number++);
            status = 1;
        }
    }
    return status;
}

BOOL Set_Calibration_Freq(long freq) {
    int r = 0;

    G_dll_active = TRUE;
    print_time(1);
    fprintf(G_fp_logfile, "[%d] Set_Standard_Carrier. Frequency: %ld\n", line_number++, freq);
    G_tune_freq = freq;
    freq_queue_add(G_tune_freq);
    Sleep(50);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Set_Standard_Carrier. Finished\n", line_number++);
    G_dll_active = FALSE;
    return r;
}

/* A new correction makes the PSoC firmware tune 100 Hz too high and then back. In CW it does each of these
 * steps, and uses the correction, only when the frequency changes: it stayed 100 Hz off, and AUTO took that
 * for an error (Ron, 2026-12-30). So the frequency is moved a little, with time for the radio to follow. */
static void Cal_settle_radio(void) {
    static const int away[] = { 10, 20, 10, 0 };
    int i;

    if (G_tune_freq == 0 || G_TX)
        return;
    for (i = 0; i < 4; i++) {
        freq_queue_add(G_tune_freq + away[i]);
        Sleep(60);
    }
}

/* Sets the correction in the radio, which keeps it in its EEPROM. TRUE = the radio has it.
 * The PSoC firmware marks a value as received before it has arrived and can then store the one it
 * had before (AUTO "corrected", the next CHECK still showed the old error, 2026-12-29). So the value
 * is read back and sent again until it is right. */
int Freq_Set_Transceiver_Calibration(int int_part, int dec_part) {
    int want = int_part * 100 + dec_part;
    int got = 0;
    int tries = 0;
    int readable = FALSE;
    int sent = FALSE;
    int status = FALSE;

    print_time(1);
    fprintf(G_fp_logfile, "[%d] Freq_Set_Transceiver_Calibration. int_part: %d, dec_part: %d\n",
            line_number++, int_part, dec_part);
    if (want < -CAL_PPM_LIMIT || want > CAL_PPM_LIMIT) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Freq_Set_Transceiver_Calibration. Out of range, not sent\n", line_number++);
        return FALSE;
    }
    G_dll_active = TRUE;
    while (tries < 5 && !status && !Radio_lost()) {
        tries++;
        sent = Radio_send_parameters(CMD_SET_XTAL_INT, int_part, 1) > 0;
        sent = Radio_send_parameters(CMD_SET_XTAL_DEC, dec_part, 1) > 0 && sent;
        Sleep(60);
        if (Radio_get_ppm(&got)) {
            readable = TRUE;
            status = (got == want);
        }
    }
    if (!readable && sent)
        status = TRUE;          /* cannot be read back: sent every time, as good as before */
    G_dll_active = FALSE;
    Cal_settle_radio();
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Freq_Set_Transceiver_Calibration. %s after %d time(s). wanted: %d, radio has: %d, read back: %d\n",
            line_number++, status ? "Set" : "NOT SET", tries, want, got, readable);
    return status;
}

int Manual_Calibration_Set(uint8_t accept);

/* Everything the calibration changed goes back. */
static void Cal_restore(void) {
    G_cal_no_rit = FALSE;
    G_mode = previous_mode;
    if (G_tune_freq == cal_freq)
        G_tune_freq = previous_freq;
    ModeChanged(previous_mode);
    freq_queue_add(G_tune_freq);
    SDRcore_recv_send_param(CMD_SET_MAIN_MODE, previous_mode_number);
    SDRcore_trans_send_param(CMD_SET_MAIN_MODE, previous_mode_number);
    G_Proficio_Allow_Temp_Check = TRUE;
}

/* What is running, and it is not running any more. */
static int Cal_take(void) {
    int kind;

    pthread_mutex_lock(&cal_lock);
    kind = cal_running;
    cal_running = CAL_OFF;
    pthread_mutex_unlock(&cal_lock);
    return kind;
}

static void Cal_start(int kind) {
    int pitch = -G_CW_Offset;
    int range;

    if (cal_running) {
        print_time(1);
        fprintf(G_fp_logfile, "[%d] Cal_start. Already running, ignored\n", line_number++);
        return;
    }
    Manual_Calibration_Set(FALSE);
    cal_new_known = FALSE;
    Cal_start_from_radio();
    G_Proficio_Allow_Temp_Check = FALSE;
    previous_mode = G_mode;
    previous_freq = G_tune_freq;
    previous_mode_number = mode_to_number(G_mode);
    G_cal_no_rit = TRUE;
    G_delta_drift_int = 0;
    /* Do not echo CMD_SET_MAIN_MODE to the GUI: wire 2 is both USB and DIG-U. */
    ModeChanged('C');
    Sleep(50);
    SDRcore_recv_send_param(CMD_SET_MAIN_MODE, mode_to_number('C'));
    SDRcore_trans_send_param(CMD_SET_MAIN_MODE, mode_to_number('C'));
    cal_freq = G_tune_freq;
    Cal_settle_radio();
    /* 40 ppm for the radio and 20 Hz for a broadcast station */
    range = (int) (cal_freq * 40e-6) + 20;
    if (range < 50)
        range = 50;
    if (range > 800)
        range = 800;
    cal_run = (cal_run + 1) & 15;
    cal_since = Cal_Now_Ms();
    cal_running = kind;
    print_time(1);
    fprintf(G_fp_logfile, "[%d] Cal_start. %s at %u Hz, run %d, range +-%d Hz, pitch %d Hz\n", line_number++,
            kind == CAL_AUTO ? "AUTO" : "CHECK", cal_freq, cal_run, range, pitch);
    SDRcore_recv_send_param(CMD_SET_CALIBRATION_START,
            (int) (0x80000000u | (uint32_t) cal_run << 24 | (uint32_t) range << 12 | (uint32_t) pitch));
}

/* The correction (hundredths of a ppm) that takes away an error of offset Hz: carrier above (+) or below (-) the dial. */
static int Cal_new_ppm(double offset) {
    double lo = ((double) cal_freq + SSB_OFFSET + G_CW_Offset) / 1e6;       /* MHz: what the radio really makes */
    double applied = (G_int * 100 + G_dec) / 100.0 * lo;                    /* Hz the radio corrects now */
    double ppm;

    if (G_firmware_type == FIRMWARE_TYPE_PSOC)
        applied = (double) (int) applied;       /* whole Hz only, toward 0 (si5351a.c) */
    ppm = (applied - offset) / lo * 100.0;
    return (int) (ppm < 0.0 ? ppm - 0.5 : ppm + 0.5);
}

/* Stores a measured correction. */
static int Cal_store(int ppm, int hz) {
    int status = Freq_Set_Transceiver_Calibration(ppm / 100, ppm % 100);

    cal_new_known = FALSE;
    if (status) {
        Update_PPM_ini(ppm / 100, ppm % 100, hz);
        Init_PPM();
        G_Calibration_reset = TRUE;
    }
    Cal_start_from_radio();
    freq_queue_add(G_tune_freq);
    return status;
}

/* The end of a run. offset: carrier above (+) or below (-) the dial, 0.001 Hz; db: over the noise */
static void Cal_result(int kind, int reason, int offset, int db) {
    int ppm = 0;
    int status = CALIBRAITON_FAIL;

    delta = 10000;
    if (reason == CAL_REASON_OK && G_tune_freq != cal_freq)
        reason = CAL_REASON_UNSTEADY;           /* tuned away meanwhile */
    Cal_restore();
    if (reason == CAL_REASON_OK) {
        delta = offset < 0 ? (-offset + 500) / 1000 : -((offset + 500) / 1000);
        ppm = Cal_new_ppm(offset / 1000.0);
        if (ppm < -CAL_PPM_BELIEVED || ppm > CAL_PPM_BELIEVED)
            reason = CAL_REASON_TOO_FAR;
    }
    print_time(1);
    fprintf(G_fp_logfile, "[%d] Cal_result. %s at %u Hz, reason %d (0 = good), offset %.3f Hz, %d dB over the noise, correction %d -> %d\n",
            line_number++, kind == CAL_AUTO ? "AUTO" : "CHECK", cal_freq, reason, offset / 1000.0, db, G_int * 100 + G_dec, ppm);
    if (reason == CAL_REASON_OK || (reason == CAL_REASON_TOO_FAR && kind == CAL_CHECK)) {
        status = CALIBRATION_SUCCESS;
        Gui_send_param(CMD_SERVER_REPORT, SERVER_REPORT_24(SERVER_REPORT_CAL_ERROR, (offset < 0 ? -offset + 5 : -offset - 5) / 10));
    }
    if (reason == CAL_REASON_OK) {
        if (kind == CAL_CHECK) {
            cal_new_ppm = ppm;
            cal_new_delta = delta;
            cal_new_known = TRUE;
            Gui_send_param(CMD_SERVER_REPORT, SERVER_REPORT_24(SERVER_REPORT_CAL_NEW_PPM, ppm));
        } else if (!Cal_store(ppm, delta))
            status = CALIBRATION_NOT_STORED;
    }
    Gui_send_param(CMD_SERVER_REPORT, SERVER_REPORT_24(SERVER_REPORT_CAL_SIGNAL, (db & 0xFF) | reason << 8));
    Cal_report_ppm();
    Gui_send_param(CMD_SET_CALIBRATION_FINISHED, status);
    Gui_send_param(CMD_GET_SET_CAL_FREQ_DELTA, status == CALIBRATION_SUCCESS ? delta : 10000);
}

/* Flusher_thread, once a second: recv is gone, or the radio went to transmit. */
void Frequency_calibration_tick(void) {
    int kind;

    if (!cal_running || Cal_Now_Ms() - cal_since < (ULONGLONG) G_cal_time_limit)
        return;
    kind = Cal_take();
    if (!kind)
        return;
    SDRcore_recv_send_param(CMD_SET_CALIBRATION_FINISHED, 1);
    Cal_result(kind, CAL_REASON_NO_ANSWER, 0, 0);
}

static void Cal_abort(void) {
    int kind = Cal_take();

    if (kind) {
        SDRcore_recv_send_param(CMD_SET_CALIBRATION_FINISHED, 1);
        Cal_restore();
    }
    print_time(1);
    fprintf(G_fp_logfile, "[%d] CMD_SET_CAL_ABORT: %s\n", line_number++, kind ? "stopped" : "nothing was running");
}

/* MANUAL: the shift is made here (freq_queue.c), so nothing is stored until ACCEPT and a client
 * that goes away leaves the radio as it was. */
static void Manual_start(void) {
    Cal_start_from_radio();
    cal_manual_base = G_int * 100 + G_dec;
    cal_new_known = FALSE;
    G_cal_manual_ppm = 0;
    G_cal_no_rit = TRUE;
    cal_manual = TRUE;
    freq_queue_add(G_tune_freq);
    Cal_report_ppm();
}

static void Manual_step(int ppm) {
    if (!cal_manual)
        Manual_start();
    if (cal_manual_base + ppm > CAL_PPM_LIMIT)
        ppm = CAL_PPM_LIMIT - cal_manual_base;
    if (cal_manual_base + ppm < -CAL_PPM_LIMIT)
        ppm = -CAL_PPM_LIMIT - cal_manual_base;
    G_cal_manual_ppm = ppm;
    print_time(1);
    fprintf(G_fp_logfile, "[%d] Manual_step. radio: %d, shift: %d (hundredths of a ppm)\n",
            line_number++, cal_manual_base, ppm);
    freq_queue_add(G_tune_freq);
    Cal_report_ppm();
}

int Manual_Calibration_Set(uint8_t accept) {
    int status = TRUE;
    int ppm = cal_manual_base + G_cal_manual_ppm;
    int changed = G_cal_manual_ppm != 0;

    print_time(1);
    fprintf(G_fp_logfile, "[%d] Manual_Calibration_Set. accept: %d, on: %d, ppm: %d\n",
            line_number++, accept, cal_manual, ppm);
    if (!cal_manual)
        return FALSE;
    cal_manual = FALSE;
    G_cal_manual_ppm = 0;
    G_cal_no_rit = FALSE;
    if (accept && changed) {
        status = Freq_Set_Transceiver_Calibration(ppm / 100, ppm % 100);
        if (status) {
            Update_PPM_ini(ppm / 100, ppm % 100, 0);
            Init_PPM();
        }
        Cal_start_from_radio();
    }
    freq_queue_add(G_tune_freq);
    Cal_report_ppm();
    if (!status)
        Gui_send_param(CMD_SET_CALIBRATION_FINISHED, CALIBRATION_NOT_STORED);
    return status;
}

/* Client gone: a running frequency calibration is stopped, nothing is stored. */
void Frequency_calibration_release(void) {
    if (cal_manual)
        Manual_Calibration_Set(FALSE);
    if (cal_running)
        Cal_abort();
    cal_new_known = FALSE;
}

int Process_Frequency_Calibration(uint8_t command, char *buf) {
    int status = 0;
    int reset_type = 0;
    uint8_t t_opcode_data = 0;
    static short int *opcode_data = 0;
    static short int s_opcode_data = 0;
    static int *op_code_data_32;
    static int i_opcode_data;
    static uint32_t u_int_data = 0;
    static uint8_t opcode_data_8_bit;
    INT16 opcode_data_16_bit = 0;

    op_code_data_32 = (int*) &buf[1];
    memcpy(&i_opcode_data, op_code_data_32, 4);
    opcode_data_8_bit = (uint8_t) (buf[1]);
    memcpy(&opcode_data_16_bit, &buf[1], 2);
    switch (command) {
        case CMD_SET_CALIBRATION_FINISHED: //This is called by the client
            if (opcode_data_8_bit == CALIBRATION_STORE_CHECK) {     /* keep what the last CHECK found */
                int hz = cal_new_delta;
                int stored = cal_new_known && !cal_running && Cal_store(cal_new_ppm, hz);

                Cal_report_ppm();
                Gui_send_param(CMD_SET_CALIBRATION_FINISHED, stored ? CALIBRATION_SUCCESS : CALIBRATION_NOT_STORED);
                Gui_send_param(CMD_GET_SET_CAL_FREQ_DELTA, stored ? hz : 10000);
                break;
            }
            Manual_Calibration_Set(opcode_data_8_bit);
            break;

        case CMD_SET_CAL_SET_COARSE: //This is called by the client
            Manual_step(opcode_data_16_bit * 100);
            break;

        case CMD_SET_CAL_SET_FINE: //MANUAL shift in hundredths of a ppm. Also sent to the client: the correction in use
            Manual_step(opcode_data_16_bit);
            break;

        case CMD_SET_FORCE_CALIBRATION: //This is called by the client
            print_time(1);
            fprintf(G_fp_logfile, "[%d] Process_Frequency_Calibration. CMD_SET_FORCE_CALIBRATION. G_tune_freq: %d\n",
                    line_number++, G_tune_freq);
            /* 1 = MANUAL starts. 0 comes before the client asks to accept: MANUAL ends with CMD_SET_CALIBRATION_FINISHED */
            if (opcode_data_8_bit == 1)
                Manual_start();
            break;

        case CMD_SET_FREQ_CAL_CHECK: //This is called by the client: 1 = measure, change nothing
            if (opcode_data_8_bit == 1)
                Cal_start(CAL_CHECK);
            break;

        case CMD_SET_STANDARD_CARRIER: //This is called by client before starting calibration
            print_time(1);
            fprintf(G_fp_logfile, "[%d] Process_Frequency_Calibration. CMD_SET_STANDARD_CARRIER. %d\n",
                    line_number++, i_opcode_data);
            Set_Calibration_Freq((long) i_opcode_data);
            break;

        case CMD_START_CALIBRATE: //This is called by the client: measure and store
            Cal_start(CAL_AUTO);
            break;

        case CMD_SET_CAL_ABORT:
            Cal_abort();
            Gui_send_param(CMD_SET_CAL_ABORT, 1);
            break;

        case CMD_SET_CALIBRATION_DATA: { //From recv: offset in 0.001 Hz, dB, run, status (1 good, 2 too weak, 3 not steady)
            int kind;

            if (!cal_running || buf[6] != cal_run) {
                print_time(1);
                fprintf(G_fp_logfile, "[%d] CMD_SET_CALIBRATION_DATA. Not for this run, dropped\n", line_number++);
                break;
            }
            kind = Cal_take();
            if (kind)
                Cal_result(kind, buf[7] == 1 ? CAL_REASON_OK : buf[7] == 3 ? CAL_REASON_UNSTEADY : CAL_REASON_WEAK,
                        i_opcode_data, (uint8_t) buf[5]);
            break;
        }

        case CMD_SET_CAL_DATA_PROCESSED: { //Only an older recv says this: it cannot do this measurement
            int kind = Cal_take();

            if (kind) {
                print_time(1);
                fprintf(G_fp_logfile, "[%d] CMD_SET_CAL_DATA_PROCESSED. recv is too old for this ms-sdr\n", line_number++);
                Cal_result(kind, CAL_REASON_NO_ANSWER, 0, 0);
            }
            break;
        }

        case CMD_SET_CAL_MODE:  //COARSE / FINE and LOOSE / TIGHT of older clients: no longer needed
        case CMD_SET_CAL_LOOSE:
            break;

        case CMD_SET_CAL_RESET:
            reset_type = opcode_data_8_bit;
            cal_new_known = FALSE;
            print_time(1);
            fprintf(G_fp_logfile, "[%d] Process_Frequency_Calibration. CMD_SET_CAL_RESET. reset_type %d \n",
                    line_number++, reset_type);
            Delete_PPM_ini();
            /* Connected radio: factory/freq/<line>/ — not PCB Create_PPM_ini tables. */
            if (!Factory_reseed_live_file("freq", "freq_cal.ini")) {
                print_time(0);
                fprintf(G_fp_logfile,
                    "[%d] CMD_SET_CAL_RESET. factory freq missing - last-resort Create_PPM_ini (PCB)\n",
                    line_number++);
                Create_PPM_ini();
            }
            Init_PPM();
            switch (reset_type) {
                case 1:
                    if (!Freq_Set_Transceiver_Calibration(G_int, G_dec))
                        Gui_send_param(CMD_SET_CALIBRATION_FINISHED, CALIBRATION_NOT_STORED);
                    //Spectrum_Waterfall_send_param(CMD_SET_SPECTRUM_WATERFALL_FREQ, G_tune_freq);
                    print_time(0);
                    fprintf(G_fp_logfile, "[%d] Process_Frequency_Calibration. CMD_SET_CAL_RESET. reset_type %d, FINISHED\n",
                            line_number++, reset_type);
                    break;
                case 0:
                    Freq_Set_Transceiver_Calibration(0, 0);
                    Update_PPM_ini(0, 0, 0);
                    break;
            }
            Cal_start_from_radio();
            Cal_report_ppm();
            freq_queue_add(G_tune_freq);
            break;
    }
    return status;
}




