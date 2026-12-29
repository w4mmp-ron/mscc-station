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
int previous_temperature = 0;
uint8_t G_Calibration_reset = FALSE;
INT32 delta = 0;


uint32_t G_calibration_freq = 0;
int G_calibration_element = 0;
int G_calibration_limit;
int G_max_element = MAX_CALIBRATION_ELEMENT;
int G_element_increament = 1;
uint8_t G_Standard_Carrier_number = 0;

//int PPM_file_exists = 0;
uint32_t G_cycle_count = 65536;
uint8_t G_check_calibration = FALSE;
static uint8_t cal_abort_pending = FALSE;
static int auto_calibration_state = 0;
static int auto_calibration_initialized = 0;
static int auto_calibration_count = 0;
static int auto_calibration_increament = 0;
static int check_calibration_state = 0;
static int check_calibration_initialized = 0;
static int check_calibration_count = 0;
static int check_calibration_increament = 0;

static void Reset_Calibration_Run_State(void) {
    auto_calibration_state = 0;
    auto_calibration_initialized = 0;
    auto_calibration_count = 0;
    auto_calibration_increament = 0;
    check_calibration_state = 0;
    check_calibration_initialized = 0;
    check_calibration_count = 0;
    check_calibration_increament = 0;
    G_check_calibration = 0;
}

static ULONGLONG cal_abort_since = 0;
#define CAL_ABORT_DRAIN_MS 35000

static void Cal_Abort_Drain_Done(const char *why) {
    cal_abort_pending = FALSE;
    cal_abort_since = 0;
    Gui_send_param(CMD_SET_CAL_ABORT, 1);
    print_time(1);
    fprintf(G_fp_logfile, "[%d] CMD_SET_CAL_ABORT: drain done (%s)\n", line_number++, why);
}

static int Cal_Abort_Drain_Blocks_Start(void) {
    ULONGLONG elapsed;
    if (!cal_abort_pending)
        return 0;
    elapsed = GetTickCount64() - cal_abort_since;
    if (elapsed >= CAL_ABORT_DRAIN_MS) {
        Cal_Abort_Drain_Done("timeout");
        return 0;
    }
    print_time(1);
    fprintf(G_fp_logfile, "[%d] CMD_SET_CAL_ABORT: start refused, drain pending (%lu ms)\n",
            line_number++, (unsigned long)elapsed);
    Gui_send_param(CMD_SET_CAL_ABORT, 2);
    return 1;
}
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

uint8_t mode_number;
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

float Convert_PPM_To_Float(int Int_part, int Dec_part) {
    float ppm_value = 0.0f;

    print_time(1);
    fprintf(G_fp_logfile, "[%d] Convert_PPM_To_Float. Int_part: %d, Dec_part: %d \n",
            line_number++, Int_part, Dec_part);
    ppm_value = (float) Int_part;
    ppm_value = ppm_value + (float) ((float) Dec_part / 100.0f);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Convert_PPM_To_Float. Finished. ppm_value: %f, Int_part: %d, Dec_part: %d \n",
            line_number++, ppm_value, Int_part, Dec_part);
    return ppm_value;
}

void Convert_PPM_To_Int(float ppm_f, int *int_part, int *dec_part) {
    /* rounded to hundredths; less than 0.1 used to become 0 */
    int ppm = (int) (ppm_f * 100.0f + (ppm_f < 0.0f ? -0.5f : 0.5f));

    *int_part = ppm / 100;
    *dec_part = ppm % 100;
    print_time(1);
    fprintf(G_fp_logfile, "[%d] Convert_PPM_To_Int. ppm_f: %.3f integer_part %d, decimal_part %d\n",
            line_number++, ppm_f, *int_part, *dec_part);
}

float calculate_ppm(uint32_t frequency) {
    int32_t real_Hz = 0;
    float f_ppm = 0.0f;

    real_Hz = frequency;
    delta = real_Hz - G_tune_freq;
    delta = (delta * -1);
    print_time(1);
    fprintf(G_fp_logfile, "[%d] calculate_ppm. Real Frequency: %d, Tune Frequency: %d, delta: %d\n",
            line_number++, real_Hz, G_tune_freq, delta);
    f_ppm = (float) ((float) ((1000000 * delta)) / (float) G_tune_freq);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] calculate_ppm. f_ppm: %.3f \n",
            line_number++, f_ppm);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] calculate_ppm. Finished\n", line_number++);
    return f_ppm;
}

int Calibrate_Si5351_Set_PPM(uint32_t frequency) {//This is called by Process_Frequency_Calibration()
    int status = 0;
    float coarse_ppm = 0.0f;
    float fine_ppm = 0.0f;
    float total_ppm = 0.0f;
    int int_part = 0;
    int dec_part = 0;
    int r = 0;

    print_time(1);
    fprintf(G_fp_logfile, "[%d] Calibrate_Si5351_Set_PPM. offset freq: %d\n", line_number++, frequency);
    coarse_ppm = Convert_PPM_To_Float(G_int, G_dec);
    fine_ppm = calculate_ppm(frequency);
    total_ppm = coarse_ppm + fine_ppm;
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Calibrate_Si5351_Set_PPM. coarse_ppm: %f, fine_ppm: %f, total_ppm: %f\n",
            line_number++, coarse_ppm, fine_ppm, total_ppm);
    Convert_PPM_To_Int(total_ppm, &int_part, &dec_part);
    status = Freq_Set_Transceiver_Calibration(int_part, dec_part);
    if (status) {
        Update_PPM_ini(int_part, dec_part, delta);
        Init_PPM();
        G_Calibration_reset = TRUE;
    }
    Cal_start_from_radio();
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Calibrate_Si5351_Set_PPM. total_int_part: %d,total_dec_part: %d, Delta: %d\n", line_number++,
            int_part, dec_part, delta);
    G_cal_no_rit = FALSE;
    G_mode = previous_mode;
    G_tune_freq = previous_freq;
    ModeChanged(previous_mode);
    freq_queue_add(G_tune_freq);
    SDRcore_recv_send_param(CMD_SET_MAIN_MODE, previous_mode_number);
    SDRcore_trans_send_param(CMD_SET_MAIN_MODE, previous_mode_number);
    Cal_report_ppm();
    Gui_send_param(CMD_SET_CALIBRATION_FINISHED, status ? CALIBRATION_SUCCESS : CALIBRATION_NOT_STORED);
    Gui_send_param(CMD_GET_SET_CAL_FREQ_DELTA, status ? delta : 10000);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Calibrate_Si5351_Set_PPM. FINISHED\n", line_number++);
    return status;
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
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Freq_Set_Transceiver_Calibration. %s after %d time(s). wanted: %d, radio has: %d, read back: %d\n",
            line_number++, status ? "Set" : "NOT SET", tries, want, got, readable);
    return status;
}

void Report_Calibration(int calibration_increment) {
    Gui_send_param(CMD_SET_CALIBRATIION_PROGRESS, calibration_increment);
    print_time(1);
    fprintf(G_fp_logfile, "[%d] Report_Calibration. calibration_increment %d \n",
            line_number++, calibration_increment);
}

int Calibrate_Si5351_Initialize() //This is called by Process_Frequency_Calibration()
{
    int status = TRUE;

    print_time(1);
    fprintf(G_fp_logfile, "[%d] Calibrate_Si5351_Initialize. \n", line_number++);
    previous_mode = G_mode;
    previous_freq = G_tune_freq;
    previous_mode_number = mode_to_number(G_mode);
    G_cal_no_rit = TRUE;
    /* Do not echo CMD_SET_MAIN_MODE to the GUI: wire 2 is both USB and DIG-U. */
    ModeChanged('C');
    Sleep(50);
    G_delta_drift_int = 0;
    mode_number = mode_to_number('C');
    SDRcore_recv_send_param(CMD_SET_MAIN_MODE, mode_number);
    SDRcore_trans_send_param(CMD_SET_MAIN_MODE, mode_number);
    G_calibration_freq = G_tune_freq - (G_max_element / 2);
    G_calibration_element = 0;
    G_calibration_limit = G_max_element;
    status = CALIBRATION_INITIALIZED;
    Sleep(100);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Calibrate_Si5351_Initialize. host_calibration_freq: %d, G_calibration_freq: %d, FINISHED \n",
            line_number++, G_tune_freq, G_calibration_freq);
    return status;
}

int Calibrate_Si5351_Continue() { //This is called by Process_Frequency_Calibration
    int status = 0;
    print_time(1);
    fprintf(G_fp_logfile, "[%d] Calibrate_Si5351_Continue.\n", line_number++);
    if (G_calibration_element <= G_calibration_limit) {
        G_delta_drift_int = 0;
        freq_queue_add(G_calibration_freq);
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Calibrate_Si5351_Continue. Calling SDRcore_recv_send_param. Param: %X, Element %d, Calibration Freq: %d\n",
                line_number++, CMD_SET_CALIBRATION_START, G_calibration_element, G_calibration_freq);
        SDRcore_recv_send_param(CMD_SET_CALIBRATION_START, G_calibration_freq);
        //Spectrum_Waterfall_send_param(CMD_SET_SPECTRUM_WATERFALL_FREQ, G_calibration_freq);
        G_calibration_freq = G_calibration_freq + G_element_increament;
        G_calibration_element = G_calibration_element + G_element_increament;
        status = CALIBRATION_RUNNING;
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Calibrate_Si5351_Continue. Element %d, Calibration Freq: %d\n",
                line_number++, G_calibration_element, G_calibration_freq);
    } else {
        status = CALIBRATION_COMPLETE;
        SDRcore_recv_send_param(CMD_SET_CALIBRATION_FINISHED, 1);
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Calibrate_Si5351_Continue. CALIBRATION_COMPLETE. Element %d, Calibration Freq: %d\n",
                line_number++, G_calibration_element, G_calibration_freq);
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Calibrate_Si5351_Continue. Element %d, Calibration Freq: %d. FINISHED\n",
            line_number++, G_calibration_element, G_calibration_freq);
    return status;
}

int Calibrate_Si5351_Failed(uint32_t frequency) {//This is called by Process_Frequency_Calibration()
    static int status = 0;

    print_time(1);
    fprintf(G_fp_logfile, "[%d] Calibrate_Si5351_Failed. Operation FAILED.\n", line_number++);
    G_check_calibration = 0;
    G_cal_no_rit = FALSE;
    G_mode = previous_mode;
    G_tune_freq = previous_freq;
    ModeChanged(previous_mode);
    freq_queue_add(G_tune_freq);
    SDRcore_recv_send_param(CMD_SET_MAIN_MODE, previous_mode_number);
    SDRcore_trans_send_param(CMD_SET_MAIN_MODE, previous_mode_number);
    status = FALSE;
    print_time(0);
    G_Proficio_Allow_Temp_Check = TRUE;
    Gui_send_param(CMD_SET_CALIBRATION_FINISHED, CALIBRAITON_FAIL);
    Gui_send_param(CMD_GET_SET_CAL_FREQ_DELTA, 10000);
    G_Calibration_temperature = previous_temperature;
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Calibrate_Si5351_Failed. FINISHED\n", line_number++);
    return status;
}

int Check_Calibration_Continue() { //This is called by Process_Frequency_Calibration()
    int status = 0;
    print_time(1);
    fprintf(G_fp_logfile, "[%d] Calibrate_Si5351_Continue Called\n", line_number++);
    if (G_calibration_element <= G_calibration_limit) {
        freq_queue_add(G_calibration_freq);
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Calibrate_Si5351_Continue. Calling SDRcore_recv_send_param. Param: %X, Element %d, Calibration Freq: %u\n",
                line_number++, CMD_SET_CALIBRATION_START, G_calibration_element, G_calibration_freq);
        SDRcore_recv_send_param(CMD_SET_CALIBRATION_START, G_calibration_freq);
        //Spectrum_Waterfall_send_param(CMD_SET_SPECTRUM_WATERFALL_FREQ, G_calibration_freq);
        G_calibration_freq = G_calibration_freq + G_element_increament;
        G_calibration_element = G_calibration_element + G_element_increament;
        status = CALIBRATION_RUNNING;
    } else {
        status = CALIBRATION_COMPLETE;
        G_Proficio_Allow_Temp_Check = TRUE;
        SDRcore_recv_send_param(CMD_SET_CALIBRATION_FINISHED, 1);
    }
    return status;
}

int Check_Calibration_PPM(uint32_t frequency) {//This is called by Process_Frequency_Calibration()
    int status = 0;
    float coarse_ppm = 0.0f;
    float fine_ppm = 0.0f;
    float total_ppm = 0.0f;
    int total_int_part = 0;
    int total_dec_part = 0;

    print_time(1);
    fprintf(G_fp_logfile, "[%d] Check_Calibration_PPM. delta freq: %d\n", line_number++, frequency);
    coarse_ppm = Convert_PPM_To_Float(G_int, G_dec);
    fine_ppm = calculate_ppm(frequency);
    total_ppm = coarse_ppm + fine_ppm;
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Check_Calibration_PPM. coarse_ppm: %f, fine_ppm: %f, total_ppm: %f\n", line_number++,
            coarse_ppm, fine_ppm, total_ppm);
    Convert_PPM_To_Int(total_ppm, &total_int_part, &total_dec_part);
    G_Calibration_temperature = previous_temperature;
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Check_Calibration_PPM. total_int_part: %d,total_dec_part: %d, delta: %d\n",
            line_number++, total_int_part, total_dec_part, delta);
    G_cal_no_rit = FALSE;
    G_mode = previous_mode;
    G_tune_freq = previous_freq;
    ModeChanged(previous_mode);
    freq_queue_add(G_tune_freq);
    SDRcore_recv_send_param(CMD_SET_MAIN_MODE, previous_mode_number);
    SDRcore_trans_send_param(CMD_SET_MAIN_MODE, previous_mode_number);
    Cal_report_ppm();
    Gui_send_param(CMD_SET_CALIBRATION_FINISHED, CALIBRATION_SUCCESS);
    Gui_send_param(CMD_GET_SET_CAL_FREQ_DELTA, delta);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Check_Calibration_PPM. Finished\n", line_number++);
    return status;
}

void Process_Check_Calibration(uint8_t command, char *buf, uint8_t state) {
    static uint8_t t_opcode_data = 0;
    static short int *opcode_data = 0;
    static short int s_opcode_data = 0;
    static int *op_code_data_32;
    static int i_opcode_data;
    static uint32_t u_int_data = 0;
    static uint8_t opcode_data_8_bit;

    op_code_data_32 = (int*) &buf[1];
    memcpy(&i_opcode_data, op_code_data_32, 4);
    opcode_data_8_bit = (uint8_t) (buf[1]);

    switch (state) {
        case CMD_SET_FREQ_CAL_CHECK:
            //previous_delta = G_delta_drift_int;
            G_Proficio_Allow_Temp_Check = FALSE;
            Cal_start_from_radio();
            print_time(1);
            fprintf(G_fp_logfile, "[%d] Check_Calibration. G_int: %d, G_dec: %d\n",
                    line_number++, G_int, G_dec);
            G_max_element = 100;
            G_element_increament = 1;
            check_calibration_initialized = Calibrate_Si5351_Initialize();
            if (check_calibration_initialized == CALIBRATION_INITIALIZED) {
                SDRcore_recv_send_param(CDM_SET_CALIBRATE_CYCLE_COUNT, G_cycle_count);
                check_calibration_state = Check_Calibration_Continue(i_opcode_data);
            }
            break;
        case CMD_SET_CALIBRATION_DATA: //The SDRcore-recv calibration routine has finished
            print_time(1);
            fprintf(G_fp_logfile, "[%d] Check_Calibration. CMD_SET_CALIBRATION_DATA \n", line_number++);
            if (i_opcode_data == 0) {//The SDRcore-recv calibration routine failed
                Calibrate_Si5351_Failed(i_opcode_data);
            } else {
                Check_Calibration_PPM(i_opcode_data);
            }
            check_calibration_state = 0;
            check_calibration_initialized = 0;
            check_calibration_count = 0;
            check_calibration_increament = 0;
            G_Proficio_Allow_Temp_Check = TRUE;
            break;
        case CMD_SET_CAL_DATA_PROCESSED: //The SDRcore-recv calibration routine is running 
            print_time(1);
            fprintf(G_fp_logfile, "[%d] Check_Calibration. CMD_SET_CAL_DATA_PROCESSED \n", line_number++);
            if (opcode_data_8_bit == CALIBRATION_SUCCESS) { // and returned the current frequency under test
                if (check_calibration_state == CALIBRATION_RUNNING) {
                    check_calibration_state = Check_Calibration_Continue(i_opcode_data);
                    Report_Calibration(check_calibration_increament);
                    check_calibration_count++;
                    check_calibration_increament++;
                }
            } else {
                Calibrate_Si5351_Failed(i_opcode_data);
                check_calibration_state = 0;
                check_calibration_initialized = 0;
                check_calibration_count = 0;
                check_calibration_increament = 0;
                Sleep(100);
                G_check_calibration = FALSE;
            }
    }
}

/* MANUAL: the shift is made here (freq_queue.c), so nothing is stored until ACCEPT and a client
 * that goes away leaves the radio as it was. */
static void Manual_start(void) {
    Cal_start_from_radio();
    cal_manual_base = G_int * 100 + G_dec;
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
    char buf[8] = {0};

    if (cal_manual)
        Manual_Calibration_Set(FALSE);

    if (auto_calibration_state == CALIBRATION_RUNNING || check_calibration_state == CALIBRATION_RUNNING ||
            auto_calibration_state == CALIBRATION_COMPLETE || check_calibration_state == CALIBRATION_COMPLETE)
        Process_Frequency_Calibration(CMD_SET_CAL_ABORT, buf);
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

        case CMD_SET_FREQ_CAL_CHECK: //This is called by the client 
            if (opcode_data_8_bit == 1 && Cal_Abort_Drain_Blocks_Start())
                break;
            G_check_calibration = opcode_data_8_bit;
            if (G_check_calibration == 1) {
                print_time(1);
                fprintf(G_fp_logfile, "[%d] Process_Frequency_Calibration. CMD_SET_FREQ_CAL_CHECK. Calling Check_Calibration. G_check_only: %d\n",
                        line_number++, G_check_calibration);
                Process_Check_Calibration(command, buf, CMD_SET_FREQ_CAL_CHECK);
                previous_temperature = G_Calibration_temperature;
            }
            print_time(0);
            fprintf(G_fp_logfile, "[%d] Process_Frequency_Calibration. CMD_SET_FREQ_CAL_CHECK. G_check_only: %d\n",
                    line_number++, G_check_calibration);

            break;

        case CMD_SET_STANDARD_CARRIER: //This is called by client before starting calibration
            print_time(1);
            fprintf(G_fp_logfile, "[%d] Process_Frequency_Calibration. CMD_SET_STANDARD_CARRIER. %d\n",
                    line_number++, i_opcode_data);
            Set_Calibration_Freq((long) i_opcode_data);
            break;

        case CMD_START_CALIBRATE: //This is called by the client
            if (Cal_Abort_Drain_Blocks_Start())
                break;
            print_time(1);
            fprintf(G_fp_logfile, "[%d] Process_Frequency_Calibration. CMD_START_CALIBRATE. \n", line_number++);
            Manual_Calibration_Set(FALSE);
            Cal_start_from_radio();
            freq_queue_add(G_tune_freq);
            G_Proficio_Allow_Temp_Check = FALSE;
            G_delta_drift_int = 0;
            previous_temperature = G_Calibration_temperature;
            auto_calibration_initialized = Calibrate_Si5351_Initialize();
            if (auto_calibration_initialized == CALIBRATION_INITIALIZED) {
                SDRcore_recv_send_param(CDM_SET_CALIBRATE_CYCLE_COUNT, G_cycle_count);
                auto_calibration_state = Calibrate_Si5351_Continue();
            }
            break;

        case CMD_SET_CAL_ABORT: {
            int stepping = (auto_calibration_state == CALIBRATION_RUNNING ||
                            check_calibration_state == CALIBRATION_RUNNING);
            int finishing = (auto_calibration_state == CALIBRATION_COMPLETE ||
                             check_calibration_state == CALIBRATION_COMPLETE);
            int owed = stepping || finishing;
            int old_match = (auto_calibration_initialized == CALIBRATION_INITIALIZED ||
                             check_calibration_initialized == CALIBRATION_INITIALIZED ||
                             G_check_calibration ||
                             stepping);
            print_time(1);
            if (owed) {
                cal_abort_pending = TRUE;
                cal_abort_since = GetTickCount64();
            }
            if (owed || old_match) {
                Reset_Calibration_Run_State();
                G_cal_no_rit = FALSE;
                G_mode = previous_mode;
                G_tune_freq = previous_freq;
                ModeChanged(previous_mode);
                freq_queue_add(G_tune_freq);
                SDRcore_recv_send_param(CMD_SET_MAIN_MODE, previous_mode_number);
                SDRcore_trans_send_param(CMD_SET_MAIN_MODE, previous_mode_number);
                G_Calibration_temperature = previous_temperature;
                G_Proficio_Allow_Temp_Check = TRUE;
                if (stepping)
                    SDRcore_recv_send_param(CMD_SET_CALIBRATION_FINISHED, 1);
            }
            if (stepping)
                fprintf(G_fp_logfile, "[%d] CMD_SET_CAL_ABORT: stepping, finish sent\n", line_number++);
            else if (finishing)
                fprintf(G_fp_logfile, "[%d] CMD_SET_CAL_ABORT: finishing, finish already sent\n", line_number++);
            else if (cal_abort_pending)
                fprintf(G_fp_logfile, "[%d] CMD_SET_CAL_ABORT: nothing new owed, drain still pending\n", line_number++);
            else {
                fprintf(G_fp_logfile, "[%d] CMD_SET_CAL_ABORT: nothing owed\n", line_number++);
                Cal_Abort_Drain_Done("nothing owed");
            }
            break;
        }

        case CMD_SET_CALIBRATION_DATA: //This is called by SDRcore_recv and ends the calibration with success for fail
            if (cal_abort_pending) {
                fprintf(G_fp_logfile, "[%d] CMD_SET_CAL_ABORT: dropped CMD_SET_CALIBRATION_DATA\n", line_number++);
                Cal_Abort_Drain_Done("recv finish reply");
                break;
            }
            if (!G_check_calibration) {
                print_time(1);
                fprintf(G_fp_logfile, "[%d] Process_Frequency_Calibration. CMD_SET_CALIBRATION_DATA \n", line_number++);
                if (i_opcode_data == 0) {//The SDRcore-recv calibration routine failed
                    Calibrate_Si5351_Failed(i_opcode_data);
                } else {//The SDRcore-recv calibration routine finished successfully
                    auto_calibration_state = Calibrate_Si5351_Set_PPM(i_opcode_data);
                }
                auto_calibration_state = 0;
                auto_calibration_initialized = 0;
                auto_calibration_count = 0;
                auto_calibration_increament = 0;
                G_Proficio_Allow_Temp_Check = TRUE;

            } else {
                Process_Check_Calibration(command, buf, CMD_SET_CALIBRATION_DATA);
            }
            print_time(0);
            fprintf(G_fp_logfile, "[%d] Process_Frequency_Calibration. CMD_SET_CALIBRATION_DATA. FINISHED \n", line_number++);
            break;

        case CMD_SET_CAL_DATA_PROCESSED: //This is called by SDRcore_recv. Calibration will continue or fail
            if (cal_abort_pending) {
                fprintf(G_fp_logfile, "[%d] CMD_SET_CAL_ABORT: dropped CMD_SET_CAL_DATA_PROCESSED\n", line_number++);
                if (GetTickCount64() - cal_abort_since >= CAL_ABORT_DRAIN_MS)
                    Cal_Abort_Drain_Done("timeout");
                break;
            }
            if (!G_check_calibration) {
                print_time(1);
                fprintf(G_fp_logfile, "[%d] Process_Frequency_Calibration. CMD_SET_CAL_DATA_PROCESSED \n", line_number++);
                if (opcode_data_8_bit == CALIBRATION_SUCCESS) {
                    if (auto_calibration_state == CALIBRATION_RUNNING) {
                        auto_calibration_state = Calibrate_Si5351_Continue();
                        Report_Calibration(auto_calibration_increament);
                        auto_calibration_count++;
                        auto_calibration_increament++;

                    }
                } else {
                    Calibrate_Si5351_Failed(i_opcode_data);
                    auto_calibration_state = 0;
                    auto_calibration_initialized = 0;
                    auto_calibration_count = 0;
                    auto_calibration_increament = 0;
                    Sleep(100);
                }
            } else {
                Process_Check_Calibration(command, buf, CMD_SET_CAL_DATA_PROCESSED);
            }
            print_time(0);
            fprintf(G_fp_logfile, "[%d] Process_Frequency_Calibration. CMD_SET_CAL_DATA_PROCESSED. FINISHED \n", line_number++);
            break;

        case CMD_SET_CAL_MODE: //This is called by the client
            G_check_calibration = 0;
            print_time(1);
            fprintf(G_fp_logfile, "[%d] Process_Frequency_Calibration. CMD_SET_CAL_MODE. mode: %d \n",
                    line_number++, opcode_data_8_bit);
            switch (opcode_data_8_bit) {
                case 0: //Course mode
                    G_max_element = 500;
                    G_element_increament = 5;
                    break;
                case 1: //Fine Mode
                    G_max_element = 100;
                    G_element_increament = 1;
                    break;
            }
            print_time(0);
            fprintf(G_fp_logfile, "[%d] Process_Frequency_Calibration. CMD_SET_CAL_MODE. mode: %d G_int: %d, G_dec: %d, FINISHED\n",
                    line_number++, opcode_data_8_bit,G_int, G_dec);
            break;

        case CMD_SET_CAL_RESET:
            reset_type = opcode_data_8_bit;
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

        case CMD_SET_CAL_LOOSE:
            print_time(1);
            SDRcore_recv_send_param(CMD_SET_CAL_LOOSE, opcode_data_8_bit);
            fprintf(G_fp_logfile, "[%d] Process_Frequency_Calibration. CMD_SET_CAL_LOOSE. opcode_data_8_bit: %d. FINISHED\n",
                    line_number++, opcode_data_8_bit);

            break;
    }
    return status;
}




