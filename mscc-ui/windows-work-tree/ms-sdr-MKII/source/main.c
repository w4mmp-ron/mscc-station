#include "extern.h"
#define _CRT_SECURE_NO_WARNINGS 1
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <limits.h>
#include <sys/types.h>
#include <string.h>
#include <errno.h>
#include <sys/timeb.h>

#include "usbavrcmd.h"
//#include <usb.h>
#include "SRDLL.h"

#include "version.h"
#include "band_stack.h"
#include "startup.h"
#include "iq.h"
#include "factory_seed.h"
//Pthreads

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#define new DEBUG_NEW
#endif
//#define CONSOLEWND	1	// set to 1 if the console window for capturing _cprintf() output is needed

typedef enum {
    extHw_modeRX = 0
    , extHw_modeTX = 1
} extHw_ModeRxTxT;

uint32_t line_number = 0;

BOOL hasconsole = FALSE;

#define MULTUS_VID 0x16C0
#define MULTUS_PID 0x05DC
#define MULTUS_MAJOR_VERSION_119 1
#define MULTUS_MINOR_VERSION_81 1
#define MULTUS_MAJOR_VERSION_MKII 124
#define MULTUS_MINOR_VERSION_MKII 92

pid_t G_main_pid;
FILE *G_fp_logfile;
const char *homedir;
TCHAR G_serial_number[80] = {0};
char G_Multus_serial_number[80] = {0};
char G_Usb_serial_number[80] = {0};
uint32_t G_tune_freq;
static volatile int g_recv_freq = 0;   /* receive frequency (Hz, RIT included) as told to recv; 0 = none yet */
uint8_t G_serial_number_success = TRUE;
uint8_t G_cw_firmware_option = 0;
int G_Hw_Started = TRUE;
char G_mode = 'U';
static char G_previous_mode;
int G_SetModeRxTX = FALSE;
int G_network_initialized = FALSE;
int G_dll_active = FALSE;
int G_transceiver_initialization_status = TRUE;
uint8_t G_setting_power_band = 0;
uint16_t G_previous_power_band = 0;
uint16_t G_prvious_power_level = 0;
uint16_t G_gui_port = 0;
uint16_t G_ms_sdr_port = 0;
uint16_t G_sdrcore_recv_port = 0;
uint16_t G_sdrcore_trans_port = 0;
uint16_t G_spectrum_port = 0;
uint16_t G_waterfall_port = 0;
uint16_t G_RPI_mscc_port = 0;
char G_gui_IP[PATH_MAX];
char G_ms_sdr_IP[PATH_MAX];
char G_RPI_IP[PATH_MAX];
uint16_t G_band_normal = 0;
uint8_t G_pcb_version = 0;
/* mscc.ini PROFICIO-MKII=1 (default) → run MKII PTT sense thread; 0 = legacy */
uint8_t G_proficio_mkii = 1;
int G_previous_high_cut = 3000;
uint8_t G_gui_running = 0;
uint8_t G_all_threads_run = 1;
uint8_t G_main_thread_run = 1;
ULONG32 G_thread_sleep_time = THREAD_SLEEP_TIME;
uint8_t G_calibration_mode = 0;
uint8_t G_iq_cal_active = 0;   /* 3.188: I/Q calibration session: mode changes still go to the radio */
uint8_t G_in_IQ_calibration_mode = 0;
uint8_t G_Speaker_Mute_Status = 0;
ULONG64 G_Heart_beat = 0;
uint8_t G_delete_SDRcore_init_files = 0;
uint8_t G_delete_Comm_port_init_file = 0;
uint8_t G_Message_Box_Displayed = 0;
uint8_t G_Rit_Status = 0;
int32_t G_Rit_Offset = 0; /* signed Hz (3.202, as Pi; was uint32_t) */
uint8_t G_Rit_Step = 0;
uint8_t G_CW_Snap_Running = 0;
int G_CW_Offset = -600;
INT8 G_int = 0;
INT8 G_dec = 0;
INT16 G_current_int = 0;
INT16 G_current_dec = 0;
int G_current_PPM = 0;
int G_Tune_Power = 0;
uint8_t G_TX = 0;
uint8_t G_TX_Inhibit = FALSE;
int G_High_Power_Count = 0;
uint8_t G_High_Power_Toggle = 0;
uint8_t G_Tune = FALSE;
uint8_t G_PTT = FALSE;
uint8_t G_PTT_Switch_Allow = TRUE;
uint8_t G_PTT_Switch_Active = 0;
/* 3.233 (Pi 3.232): the client runs RADE voice (client sends 0xBC 1 / 0). Foot switch release
 * then holds TX for RADE_EOO_HOLD_MS so the client's end-of-over frame goes out. */
volatile uint8_t G_rade_mode = FALSE;
uint8_t G_Allow_Log_Write = TRUE;
uint8_t G_Threads_Started = FALSE;
int G_major_version = 0;
int G_minor_version = 0;
int G_firmware_type = FIRMWARE_TYPE_UNKNOWN;
int G_firmware_version_packed = 0;
char G_l_path[MAX_PATH] = { 0 };
long t = 0;
uint8_t G_Sound_Device = 0;

char G_log_file_name[PATH_MAX] = {0};
int G_comm_port_status = FALSE;
uint16_t G_subsys_initialized = 0x0000;
int ret = 0;

struct band_stack G_band_stack[10];

//For the Get_Key_Down_Status
pthread_t G_Get_Key_Status_thread;
int G_Get_Key_Status_rc;
int G_key;
int G_Get_Key_Status_Thread_Running = 1;

//For the CW_Command_Interface_thread
pthread_t G_CW_Command_Interface_thread;
int G_CW_Command_Interface_rc;

//For the flusher thread
pthread_t G_Flusher_thread;
int G_Flusher_thread_rc;

//For the last used updater thread

pthread_t G_Check_temperature_thread;
int G_Check_temperature_rc;

pthread_t G_Power_thread;
int G_Check_Power_rc;

pthread_t G_Bias_thread;
int G_Bias_rc;

pthread_t G_Freq_Queue_thread;
int G_Freq_Queue_rc;

pthread_t G_Master_controller_thread;
int G_Master_controller_rc;

pthread_t G_Meter_main_thread;
int G_Meter_main_rc;

pthread_t G_IQBD_thread;
int G_IQBD_rc;

pthread_t G_CW_thread;
int G_CW_rc;

pthread_t G_MFC_thread;
int G_MFC_rc;

pthread_t G_PWM_thread;
int G_PWM_rc;

pthread_t G_Display_thread;
int G_Display_rc;

pthread_t G_Message_thread;
int G_Message_rc;

pthread_t G_PTT_thread;
int G_PTT_rc;

extern struct sockaddr_in si_me;
extern struct sockaddr_in si_other;
extern struct sockaddr_in si_gui;
extern struct sockaddr_in si_RPI_mscc;
extern int dll_s;
extern int gui_s;
extern int RPI_mscc_s;
extern int recv_len;

pthread_mutex_t Master_Device_Token_available = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t Freq_Queue_Token_available = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t Display_Queue_Token_available = PTHREAD_MUTEX_INITIALIZER;


void signal_callback_handler(int signum) {
    print_time(0);
    fprintf(G_fp_logfile, "[%d] signal_callback_handler. signal: %d\n", line_number++, signum);
    pthread_exit(NULL);
    //exit(signum);
}

/* Create %LocalAppData%\MSCC-Avalonia, then ...\server. Once per process. (Unused since 2026-12-11: the path ends in MSCC-NET9, so it returns at once.) */
static void Ensure_config_dir(void) {

    static int done = 0;
    char parent[MAX_PATH];
    size_t len;
    size_t cut;
    const char suffix[] = "/server";

    if (done)
        return;

    len = strlen(G_l_path);
    cut = sizeof(suffix) - 1;
    if (len <= cut || (len - cut) >= sizeof(parent))
        return;
    if (strcmp(G_l_path + (len - cut), suffix) != 0)
        return;

    memcpy(parent, G_l_path, len - cut);
    parent[len - cut] = '\0';

    done = 1;
    if (CreateDirectoryA(parent, NULL) == 0 && GetLastError() != ERROR_ALREADY_EXISTS)
        return;
    if (CreateDirectoryA(G_l_path, NULL) == 0 && GetLastError() != ERROR_ALREADY_EXISTS)
        return;
}

char* My_getenv(char* myenv) {

    //FILE* Multus_ini;
    WCHAR path[MAX_PATH] = { 0 };
    PWSTR lpPath = path;
    int lenght = 0;

    memset(G_l_path, 0, sizeof(G_l_path));

    HRESULT hr = SHGetKnownFolderPath(&FOLDERID_LocalAppData, 0, NULL, &lpPath);
    //fprintf("get_serial_number -> Get folder path \n");
    if (SUCCEEDED(hr)) {
        WideCharToMultiByte(CP_ACP, WC_COMPOSITECHECK, lpPath, -1, G_l_path, sizeof(G_l_path), NULL, NULL);
        strcat(G_l_path, "/MSCC-NET9");   /* 2026-12-11 (Ron): back to MSCC-NET9, the folder the WPF installer seeds (MSCC-Avalonia/server since 11-29 was Stew's Avalonia layout) */
        //printf("getenv: %s\n", G_l_path);
    }
    //$HOME = G_l_path;
    Ensure_config_dir();
    return G_l_path;
}

void sig_term_handler(int signum) {
    print_time(0);
    fprintf(G_fp_logfile, "[%d] sig_term_handler. Calling stop_all. signal: %d\n", line_number++, signum);
    Stop_all(1, 0);
}

int Get_random_time(void) {
    int num = 0;
    //num = (rand() % (1500 - 100 + 1));
    num = (rand() % 10);
    if (num <= 0) {
        num = 1;
    }
    if (num > 10) {
        num = 10;
    }
    if (num <= 0 || num > 10) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Get_random_time. num: %d\n", line_number++, num);
    }
    return num;
}

char mode_to_letter(int number) {
    char mode = 'N';

    switch (number) {
        case MODE_AM:
            mode = 'A';
            break;
        case MODE_LSB:
            mode = 'L';
            break;
        case MODE_USB:
            mode = 'U';
            break;
        case MODE_CW:
            mode = 'C';
            break;
        case MODE_TUNE:
            mode = 'T';
            break;
        case MODE_FM:
            mode = 'F';
            break;
        case 6:
            mode = 'D';
            break;
    }
    return mode;
}

int mode_to_number(char mode) {
    int mode_number = 9;

    switch (mode) {
        case MODE_AM_LETTER:
            mode_number = MODE_AM;
            break;
        case MODE_LSB_LETTER:
            mode_number = MODE_LSB;
            break;
        case MODE_USB_LETTER:
            mode_number = MODE_USB;
            break;
        case MODE_CW_LETTER:
            mode_number = MODE_CW;
            break;
        case MODE_TUNE_LETTER:
            mode_number = MODE_TUNE;
            break;
        case MODE_FM_LETTER:
            mode_number = MODE_FM;
            break;
    }
    return mode_number;
}

static void Ensure_log_dir(const char *file_name)
{
    char dir[PATH_MAX];
    size_t n, i;
    if (file_name == NULL || file_name[0] == '\0') return;
    strncpy(dir, file_name, sizeof(dir) - 1);
    dir[sizeof(dir) - 1] = '\0';
    n = strlen(dir);
    while (n > 0 && dir[n - 1] != '/' && dir[n - 1] != '\\') n--;
    if (n < 4) return;
    dir[n - 1] = '\0';                       /* directory part only */
    for (i = 3; dir[i] != '\0'; i++) {
        if (dir[i] == '/' || dir[i] == '\\') {
            char c = dir[i];
            dir[i] = '\0';
            CreateDirectoryA(dir, NULL);     /* parents; errors ignored */
            dir[i] = c;
        }
    }
    CreateDirectoryA(dir, NULL);             /* the log folder; exists is fine */
}

int Open_log_file() {
    FILE *log_file_dir;
    char log_file__dir_name[PATH_MAX] = {0};
    char log_file_record[PATH_MAX] = {0};

   if ((homedir = My_getenv("HOME")) != NULL) {
        strcpy(log_file__dir_name, homedir);
        strcat(log_file__dir_name, "/log_file_dir.ini");
        log_file_dir = fopen(log_file__dir_name, "r");
        if (log_file_dir != NULL) {
            fgets(log_file_record, sizeof(log_file_record), log_file_dir);
            char* start = strstr(log_file_record, "LOGFILE_DIRECTORY");
            if (start != NULL) {
                start += 18;
                char* end = strstr(start, ";");
                if (end != NULL) {
                    size_t size = (size_t)(end - start);
                    strcpy(G_log_file_name, homedir);
                    strncat(G_log_file_name, start, size);
                    strcat(G_log_file_name, "/ms-sdr.log");
                    printf("[%d] Open_log_file. User File Name: %s\n", line_number++, G_log_file_name);
                }
            }
            fclose(log_file_dir);
        }
        Ensure_log_dir(G_log_file_name);
        G_fp_logfile = fopen(G_log_file_name, "w");
        if (G_fp_logfile == NULL) {
            printf("[%d] Open_log_file. File Open Failed: %s\n", line_number++, G_log_file_name);
            G_fp_logfile = stderr;   /* 2026-12-11: no log file = console, never fprintf(NULL) (crashed in Stop_all) */
            return 0;
        }
        printf("[%d] Open_log_file. Finished\n", line_number++);
        fprintf(G_fp_logfile, "[%d] Logfile Opened.  Logfile: %s\n", line_number++, G_log_file_name);
    }
    return 1;
}

/*int Open_log_file() {
    FILE* log_file_dir;
    char log_file__dir_name[PATH_MAX] = { 0 };
    char log_file_record[PATH_MAX] = { 0 };

    struct {
        char* start;
        char* end;
        int size;
    } log_file_dir_field;

    if ((homedir = My_getenv("HOME")) != NULL) {
        strcpy(log_file__dir_name, homedir);
        strcat(log_file__dir_name, "/log_file_dir.ini");
        log_file_dir = fopen(log_file__dir_name, "r");
        if (log_file_dir != NULL) {
            fgets(log_file_record, sizeof(log_file_record), log_file_dir);
            log_file_dir_field.start = strstr(log_file_record, "LOGFILE_DIRECTORY");
            log_file_dir_field.start = log_file_dir_field.start + 18;
            //Now find the ending point
            log_file_dir_field.end = strstr(log_file_dir_field.start, ";");
            log_file_dir_field.size = (log_file_dir_field.end - (log_file_dir_field.start));
            strcpy(G_log_file_name, homedir);
            strncat(G_log_file_name, log_file_dir_field.start, log_file_dir_field.size);
            strcat(G_log_file_name, "/ms-sdr.log");
            printf("[%d] Open_log_file. User File Name: %s\n", line_number++, G_log_file_name);
            fclose(log_file_dir);
        }
        G_fp_logfile = fopen(G_log_file_name, "w");
        if (G_fp_logfile == NULL) {
            printf("[%d] Open_log_file. File Open Failed: %s\n", line_number++, G_log_file_name);
            return 0;
        }
        printf("[%d] Open_log_file. Finished\n", line_number++);
        fprintf(G_fp_logfile, "[%d] Logfile Opened.  Logfile: %s\n", line_number++, G_log_file_name);
    }
    return 1;
}*/
void Reset_Logfile() {
    time_t tim;
    struct tm *local_time;
    static byte log_reset = FALSE;

    tim = time(NULL);
    local_time = localtime(&tim);
    if (local_time->tm_hour == 0 && log_reset == FALSE) {
        G_Allow_Log_Write = FALSE;
        log_reset = TRUE;
        line_number = 0;
        fflush(G_fp_logfile);
        fclose(G_fp_logfile);
        Open_log_file();
        G_Allow_Log_Write = TRUE;
    }
    if (local_time->tm_hour != 0 && log_reset == TRUE) {
        log_reset = FALSE;
    }
}

void print_time(int print_new_line) {
    time_t tim;
    //unsigned long usec;
    tim = time(NULL);
    struct tm *now;
    struct timeb my_start;
    unsigned short mills = 0;

    if (G_Allow_Log_Write == TRUE) {
        now = gmtime(&tim);
        ftime(&my_start);
        mills = my_start.millitm;
        if (print_new_line == 1)fprintf(G_fp_logfile, "\n");
        fprintf(G_fp_logfile, "[%02d:%02d:%02d:%02d:%03lu]", now->tm_mday, now->tm_hour, now->tm_min, now->tm_sec, mills);
    }
}

void* Flusher_thread(void* t) {
    int gui_count = 0;
    int servers_count = 0;
    static ULONG64 previous_heart_beat = 0;
    static ULONG64 previous_sdrcore_recv_keep_alive = 0;
    static ULONG64 previous_sdrcore_trans_keep_alive = 0;
    int servers_failed = 0;
    uint8_t op_code;
    int op_data;
    int comm_port_status = FALSE;
    byte comm_port_retry = 0;
    int thread_status = 2;
    uint32_t previous_startup_freq = 0;

    print_time(0);
    fprintf(G_fp_logfile, "[%d] Flusher_thread. thread started \n", line_number++);
    op_code = CMD_CHECK_GUI_STATUS;
    op_data = 1;
    while (G_all_threads_run) {
        /* 3.202 (as Pi): 1 s loop, was 3 s. Keep-alive (0xF4) to the client every 1 s while a
         * session is active; client timeout ~15 s (was ~45 s at 3 s x 15). */
        if (G_MSCC_Initialized == 1 || G_client_session_active) {
            Gui_send_param(CMD_SET_KEEP_ALIVE, KEEP_ALIVE_FROM_CLIENT);
        }
        Sleep(1000);

        /* Volume / mic gain sliders: write user_controls.ini once, after the last step. */
        if (G_User_Controls_Save_Pending > 0) {
            G_User_Controls_Save_Pending--;
            if (G_User_Controls_Save_Pending == 0) {
                User_Controls_Update_Init_File();
            }
        }

        /* Power cal slider: send the band's value to the radio (0xC8) after the last step. */
        if (G_Radio_Cal_Save_Pending > 0)
            Radio_cal_save_tick();

        /* CAT tune (AC111;): ends after 10 s or when something else ended it. */
        Cat_tune_tick();

        Tx_limit_tick();

        Frequency_calibration_tick();

        /* cw-carrier: radio still has its CW block? (a radio reset clears it) */
        Cw_carrier_tick();

        if (G_Allow_Log_Write == TRUE) {
            fflush(G_fp_logfile);
            if (previous_startup_freq != G_tune_freq && G_TX == FALSE) {
                Update_Startup(G_tune_freq, G_mode);
                previous_startup_freq = G_tune_freq;
            }
            if (G_network_initialized) {
                /* ms-sdr -> cores: tagged keep-alive (payload = client-style source id) */
                SDRcore_recv_send_param(CMD_SET_KEEP_ALIVE, KEEP_ALIVE_FROM_CLIENT);
                if (g_recv_freq != 0)       /* again, for a recv that was started later */
                    SDRcore_recv_send_param(CMD_SET_MAIN_FREQ, g_recv_freq);
                SDRcore_trans_send_param(CMD_SET_KEEP_ALIVE, KEEP_ALIVE_FROM_CLIENT);
            }
            if (G_MSCC_Initialized == 1 || G_client_session_active) {
                /* ~15 s with no client keep-alive releases the session (as Pi 3.198) */
                if (gui_count++ >= 15) {
                    if (G_Heart_beat > previous_heart_beat) {
                        previous_heart_beat = G_Heart_beat;
                    }
                    else {
                        servers_failed = 1;
                    }
                    gui_count = 0;
                }
            }
            /* Cores pulse every 3 s; checked every ~10 s (as Pi; was 6 x 3 s) */
            if (G_Threads_Started == TRUE) {
                if (servers_count++ >= 10) {
                    if (G_sdrcore_recv_keep_alive > previous_sdrcore_recv_keep_alive) {
                        previous_sdrcore_recv_keep_alive = G_sdrcore_recv_keep_alive;
                    }
                    else {
                        print_time(0);
                        fprintf(G_fp_logfile,
                            "[%d] Flusher_thread. KEEP-ALIVE missing from sdrcore-recv. count still %llu\n",
                            line_number++, (unsigned long long)G_sdrcore_recv_keep_alive);
                        servers_failed = 2;
                    }
                    if (G_sdrcore_trans_keep_alive > previous_sdrcore_trans_keep_alive) {
                        previous_sdrcore_trans_keep_alive = G_sdrcore_trans_keep_alive;
                    }
                    else {
                        print_time(0);
                        fprintf(G_fp_logfile,
                            "[%d] Flusher_thread. KEEP-ALIVE missing from sdrcore-trans. count still %llu\n",
                            line_number++, (unsigned long long)G_sdrcore_trans_keep_alive);
                        if (servers_failed == 0)
                            servers_failed = 3;
                    }
                    servers_count = 0;
                }
            }
            if (servers_failed > 0) {
                print_time(0);
                switch (servers_failed) {
                case 1:
                    fprintf(G_fp_logfile, "[%d] Flusher_thread. Client FAILED: %d\n",
                        line_number++, servers_failed);
                    Session_Release();
                    /* 3.201: client gone = release the session only, servers keep running (as Linux).
                     * Was: fell through to Stop_all below, so a remote client closing stopped
                     * all the Windows servers. */
                    servers_failed = 0;
                    break;
                case 2:
                    fprintf(G_fp_logfile, "[%d] Flusher_thread. Sdrcore-recv FAILED: %d\n",
                        line_number++, servers_failed);
                    Gui_Add_Message("NO RESPONSE FROM Sdrcore-recv\n MSCC WILL NOW STOP");
                    Sleep(5000);
                    Stop_all(1, 0);
                    break;
                case 3:
                    fprintf(G_fp_logfile, "[%d] Flusher_thread. Sdrcore-trans FAILED: %d\n",
                        line_number++, servers_failed);
                    Gui_Add_Message("NO RESPONSE FROM Sdrcore-trans\n MSCC WILL NOW STOP");
                    Sleep(5000);
                    Stop_all(1, 0);
                    break;
                }
            }
        }
    }
    print_time(0);
    if (servers_failed <= 0) {
        fprintf(G_fp_logfile, "[%d] Flusher_thread . NORMAL EXIT \n", line_number++);
    } else {
        fprintf(G_fp_logfile, "[%d] Flusher_thread . ABNORMAL Exit \n", line_number++);
    }
    fflush(G_fp_logfile);
    pthread_exit(0);
    return NULL;
}

uint16_t Get_band_by_frequency(uint32_t freq, uint8_t apply_offset) {
    uint32_t offset = 0;
    uint16_t band = GENERAL_BAND;
    if (apply_offset) {
        offset = 12000;
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Get_band_by_frequency . Frequency: %u, Offset: %u \n", line_number++, freq, offset);
    if (freq >= (1800000 - offset) && freq <= (2000000 + offset)) band = 160;
    if (freq >= 3500000 - offset && freq <= 4000000 + offset) band = 80;
    if (freq >= 5330500 - offset && freq <= 5403500 + offset) band = 60;
    if (freq >= 7000000 - offset && freq <= 7300000 + offset) band = 40;
    if (freq >= 10100000 - offset && freq <= 10150000 + offset) band = 30;
    if (freq >= 14000000 - offset && freq <= 14350000 + offset) band = 20;
    if (freq >= 18068000 - offset && freq <= 18168000 + offset) band = 17;
    if (freq >= 21000000 - offset && freq <= 21450000 + offset) band = 15;
    if (freq >= 24890000 - offset && freq <= 24990000 + offset) band = 12;
    if (freq >= 28000000 - offset && freq <= 29700000 + offset) band = 10;
    if (freq >= 135700 - offset && freq <= 137800 + offset) band = 2200;
    if (freq >= 472000 - offset && freq <= 479000 + offset) band = 630;
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Get_band_by_frequency . Finished . Band: %d\n", line_number++, band);
    return band;
}

void Set_band_normal(uint32_t freq, uint8_t apply_offset) {
    uint32_t offset = 0;

    if (apply_offset) {
        offset = 12000;
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Set_band_normal . Frequency: %u, Offset: %u \n", line_number++, freq, offset);
    G_dll_active = 1;
    G_band_normal = FREQ_OUT_OF_RANGE;
    if (freq >= 500000 - offset && freq <= 30000000 + offset) G_band_normal = GENERAL_BAND;
    if (freq >= (1800000 - offset) && freq <= (2000000 + offset)) G_band_normal = 160;
    if (freq >= 3500000 - offset && freq <= 4000000 + offset) G_band_normal = 80;
    if (freq >= 5330500 - offset && freq <= 5403500 + offset) G_band_normal = 60;
    if (freq >= 7000000 - offset && freq <= 7300000 + offset) G_band_normal = 40;
    if (freq >= 10100000 - offset && freq <= 10150000 + offset) G_band_normal = 30;
    if (freq >= 14000000 - offset && freq <= 14350000 + offset) G_band_normal = 20;
    if (freq >= 18068000 - offset && freq <= 18168000 + offset) G_band_normal = 17;
    if (freq >= 21000000 - offset && freq <= 21450000 + offset) G_band_normal = 15;
    if (freq >= 24890000 - offset && freq <= 24990000 + offset) G_band_normal = 12;
    if (freq >= 28000000 - offset && freq <= 29700000 + offset) G_band_normal = 10;
    if (freq >= 135700 - offset && freq <= 137800 + offset) G_band_normal = 2200;
    if (freq >= 472000 - offset && freq <= 479000 + offset) G_band_normal = 630;
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Set_band_normal . Finished . Band: %d\n", line_number++, G_band_normal);
    G_dll_active = 0;
}

/* 2026-12-22: transmit started by the client (PTT, TUN, calibration tune). It ends when the client
 * leaves or its keep-alives stop (Session_Release); before, only VOX did, and the radio stayed in
 * transmit. CAT, the foot switch and the SWR meter go through Set_PTT / Tune_button too, which take
 * the client's mark off, so transmit started or taken over by them is left alone. */
static volatile uint8_t g_client_ptt = FALSE;
static volatile uint8_t g_client_tune = FALSE;

/* Command loop, after the client's own command was carried out. */
void Client_tx_ptt(int on_off) {
    g_client_ptt = (on_off && G_PTT) ? TRUE : FALSE;
}

void Client_tx_tune(int on_off) {
    g_client_tune = on_off ? TRUE : FALSE;
}

/* 2026-12-22 (H4): a client lost during a calibration left the radio on the calibration frequency, the
 * cores in TUNE and an unsaved calibration value in use. The frequency and mode from before are kept
 * here and put back when the client goes (Calibration_release). When the client ends a calibration it
 * restores them itself; that is seen as CMD_SET_VFO, or as tuning later than its band select.
 * G_calibration_mode is no help: the client tunes right after the band select, which clears it. */
static volatile int cal_session = FALSE;
static uint32_t cal_freq_before = 0;
static char cal_mode_before = 'U';
static time_t cal_select_at = 0;
static uint32_t cal_tuned_from = 0;     /* TX I/Q: the client tunes first, then says what it is for */
static time_t cal_tuned_at = 0;

/* Power calibration band (0xA1), TX I/Q (0x55): called before anything is changed. */
void Calibration_started(void) {
    time_t now = time(NULL);
    if (!cal_session) {
        cal_freq_before = (cal_tuned_from != 0 && now - cal_tuned_at <= 2) ? cal_tuned_from : G_tune_freq;
        cal_mode_before = (G_mode == 0 || G_mode == 'T') ? 'U' : G_mode;
        cal_session = TRUE;
    }
    cal_select_at = now;
}

/* CMD_SET_MAIN_FREQ, before G_tune_freq changes. */
void Calibration_tuned(uint32_t from, uint32_t to) {
    if (IQ_is_cal_freq(to)) {
        if (!cal_session && from != to) {
            cal_tuned_from = from;
            cal_tuned_at = time(NULL);
        }
        return;
    }
    cal_tuned_from = 0;
    if (cal_session && time(NULL) - cal_select_at > 2)
        cal_session = FALSE;
}

void Calibration_ended(void) {
    cal_session = FALSE;
}

/* Session_Release, after transmit is off. */
void Calibration_release(void) {
    int mode_number, iq = G_iq_cal_active;

    Frequency_calibration_release();
    if (!cal_session && !G_calibration_mode && !iq)
        return;
    G_calibration_mode = FALSE;
    G_iq_cal_active = FALSE;
    Power_calibration_release();
    if (!cal_session)
        return;
    cal_session = FALSE;
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Calibration_release. Client gone during a calibration: back to %u, mode %c\n",
            line_number++, cal_freq_before, cal_mode_before);
    G_tune_freq = cal_freq_before;
    ModeChanged(cal_mode_before);
    mode_number = mode_to_number(cal_mode_before);
    if (mode_number != 9) {
        SDRcore_recv_send_param(CMD_SET_MAIN_MODE, mode_number);
        SDRcore_trans_send_param(CMD_SET_MAIN_MODE, mode_number);
    }
    /* a band change makes the cores read their saved I/Q values again */
    Set_band_normal(G_tune_freq, TRUE);
    SDRcore_recv_send_param(CMD_SET_SDR_CORE_BAND, GENERAL_BAND);
    SDRcore_trans_send_param(CMD_SET_SDR_CORE_BAND, GENERAL_BAND);
    SDRcore_recv_send_param(CMD_SET_SDR_CORE_BAND, G_band_normal);
    SDRcore_trans_send_param(CMD_SET_SDR_CORE_BAND, G_band_normal);
}

/* Session_Release: the client is gone. */
void Client_tx_release(void) {
    int ptt = g_client_ptt, tune = g_client_tune;

    if (!ptt && !tune)
        return;
    g_client_ptt = FALSE;
    g_client_tune = FALSE;
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Client_tx_release. Client gone while transmitting (PTT %d, tune %d): TX off\n",
            line_number++, ptt, tune);
    if (tune) {
        if (G_Tune)
            Tune_button(FALSE, FALSE);
        SDRcore_recv_send_param(CMD_SET_TX_ON, FALSE);
        SDRcore_trans_send_param(CMD_SET_TX_ON, FALSE);
    }
    if (G_PTT && (ptt || tune))
        Set_PTT(FALSE, FALSE);
}

/* 2026-12-22 (H3): the radio stopped answering on USB. One failed exchange used to end ms-sdr, without
 * PTT off, so the radio could stay keyed. Now: transmit off everywhere and refused, USB opened again
 * once a second; when the radio is back it gets PTT off first, then its settings (it may have been
 * switched off and on). Not back after RADIO_LOST_TRIES: ms-sdr stops, as before. */
#define RADIO_LOST_TRIES 30
static volatile int g_radio_lost = FALSE;
static pthread_mutex_t radio_lost_lock = PTHREAD_MUTEX_INITIALIZER;

int Radio_lost(void) {
    return g_radio_lost;
}

int Radio_answers(void) {
    uint16_t version = 0;
    return usbControlMsgIN(CMD_GET_VERSION, 0xA55A, 0, (char*) &version, sizeof (version)) == 2;
}

/* PTT to the radio; tried 3 times. */
static BOOL radio_ptt(int transmit, int *key) {
    int i;

    if (g_radio_lost)
        return TRUE;            /* Radio_recover_thread sends PTT off */
    for (i = 0; i < 3; i++) {
        if (srSetPTTGetCWInp(transmit, key))
            return TRUE;
        Sleep(20);
    }
    return FALSE;
}

static void *Radio_recover_thread(void *t) {
    int i, key = 0;

    (void)t;
    if (G_Tune)
        Tune_button(FALSE, FALSE);
    if (G_PTT)
        Set_PTT(FALSE, FALSE);
    SetModeRxTx(FALSE, 0);
    SDRcore_recv_send_param(CMD_SET_TX_ON, FALSE);
    SDRcore_trans_send_param(CMD_SET_TX_ON, FALSE);
    if (G_client_session_active) {
        Gui_send_param(CMD_SET_TX_SET_BY_SERVER, 0);
        Gui_Add_Message("RADIO NOT ANSWERING\nTransmit is off. MSCC is trying to reach the radio again.\nCheck its power and the USB cable.");
    }
    for (i = 1; i <= RADIO_LOST_TRIES && G_all_threads_run; i++) {
        if (srReopen() && Radio_answers() && srSetPTTGetCWInp(0, &key)) {
            g_radio_lost = FALSE;
            print_time(0);
            fprintf(G_fp_logfile, "[%d] Radio_recover. radio answers again (try %d), PTT off sent\n", line_number++, i);
            Radio_restore();
            if (G_client_session_active)
                Gui_Add_Message("The radio answers again.");
            return NULL;
        }
        Sleep(1000);
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Radio_recover. radio did not come back. Calling Stop_all\n", line_number++);
    Stop_all(0, STOP_PROFICIO_COMMS);
    return NULL;
}

/* A command to the radio failed (all its tries). sure = the caller knows it is not just this command
 * that the radio refuses. */
void Radio_comms_failed(const char *what, int sure) {
    pthread_t t;
    int first;

    if (g_radio_lost)
        return;
    if (!G_network_initialized) {       /* still starting */
        Stop_all(0, STOP_PROFICIO_COMMS);
        return;
    }
    if (!sure && Radio_answers()) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Radio_comms_failed. %s failed, but the radio answers: going on\n", line_number++, what);
        return;
    }
    pthread_mutex_lock(&radio_lost_lock);
    first = !g_radio_lost;
    g_radio_lost = TRUE;
    pthread_mutex_unlock(&radio_lost_lock);
    if (!first)
        return;
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Radio_comms_failed. %s failed: transmit off, opening USB again (PTT %d, tune %d)\n",
            line_number++, what, G_PTT, G_Tune);
    if (pthread_create(&t, NULL, Radio_recover_thread, NULL) == 0)
        pthread_detach(t);
    else
        Stop_all(0, STOP_PROFICIO_COMMS);
}

void Set_PTT(int on_off, uint8_t allow_MKII_PTT_Switch) {
    static uint8_t ptt_switch_inhibited = FALSE;

    Vox_ptt_seen(on_off);   /* VOX (2026-12-13): another source takes over a VOX transmit */

    if (on_off && G_swr_fault_tx_block) {   /* 2026-11-19: SWR meter fault (swr_wifi_meter.c) */
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Set_PTT . TX refused: SWR meter fault not reset\n", line_number++);
        return;
    }
    if (on_off && g_radio_lost) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Set_PTT . TX refused: the radio does not answer\n", line_number++);
        return;
    }

    if (G_TX_Inhibit == FALSE) {
        G_dll_active = TRUE;
        g_client_ptt = FALSE;   /* Client_tx_ptt sets it again when this is the client's */
        if (on_off == TRUE && allow_MKII_PTT_Switch == FALSE) {
            G_PTT_Switch_Allow = FALSE;
            ptt_switch_inhibited = TRUE;
        }
        G_PTT = on_off;
        if (G_PTT) {
            G_spectrum_cycle_count = SPECTRUM_CYCLE_LIMIT;
        }
        SDRcore_recv_send_param(CMD_SET_TX_ON, on_off);
        SDRcore_trans_send_param(CMD_SET_TX_ON, on_off);
        SetModeRxTx(on_off, 0);
    } else {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Set_PTT . G_TX_Inhibit: %d\n", line_number++, G_TX_Inhibit);
    }
    if (on_off == FALSE && ptt_switch_inhibited == TRUE) {
        ptt_switch_inhibited = FALSE;
        G_PTT_Switch_Allow = TRUE;
    }
    G_dll_active = FALSE;
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Set_PTT. FINISHED. on_off: %d, ptt_switch_inhibited: %d, G_PTT_Switch_Allow: %d\n",
            line_number++, on_off, ptt_switch_inhibited, G_PTT_Switch_Allow);
}

int Tune_button(int on_off, uint8_t allow_MKII_PTT_Switch) {
    static uint8_t ptt_switch_inhibited = FALSE;

    print_time(0);
    fprintf(G_fp_logfile, "[%d] Tune_button called . on_off: %d, previous_mode: %c,G_mode: %c\n",
            line_number++, on_off, G_previous_mode ? G_previous_mode : '-', G_mode);   //0 = no previous mode yet; %c would log a NUL
    if (on_off && G_swr_fault_tx_block) {   /* 2026-11-19: SWR meter fault (swr_wifi_meter.c) */
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Tune_button . TX refused: SWR meter fault not reset\n", line_number++);
        return FALSE;
    }
    if (on_off && g_radio_lost) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Tune_button . TX refused: the radio does not answer\n", line_number++);
        return FALSE;
    }
    /* 2026-12-22: only "on" can be refused. Off during a bias check was refused too (radio stayed keyed). */
    if (!on_off || (G_TX_Inhibit == FALSE && G_check_bias == FALSE)) {
        G_dll_active = TRUE;
        if (on_off == TRUE && allow_MKII_PTT_Switch == FALSE) {
            G_PTT_Switch_Allow = FALSE;
            ptt_switch_inhibited = TRUE;
        }
        g_client_tune = FALSE;  /* Client_tx_tune sets it again when this is the client's */
        G_Tune = on_off;
        /* Pi 3.190 port: tell the WiFi SWR meter a tune starts BEFORE RF (its tune allowance
         * lets the tuner search without a fault; waits <= 300 ms for the meter), and that it
         * ended after unkeying (own thread). No meter / offline: skipped. */
        if (on_off)
            Swr_wifi_tune(1);
        SetModeRxTx(on_off, 0);
        if (!on_off)
            Swr_wifi_tune(0);
        //Spectrum_Waterfall_send_param(CMD_SET_TX_ON, on_off);
        if (on_off == FALSE && ptt_switch_inhibited == TRUE) {
            ptt_switch_inhibited = FALSE;
            G_PTT_Switch_Allow = TRUE;
        }
    } else {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] Tune_button . G_TX_Inhibit: %d, G_check_bias: %d\n", line_number++, G_TX_Inhibit, G_check_bias);
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Tune_button . Finished. Status: %d\n", line_number++, on_off);
    G_dll_active = FALSE;
    return on_off;
}

int static TX_Hold_Timer(int period, int reset) {
    int status = FALSE;
    static int end = 0;
    static int counter = 0;
    static int key_up_count = 0;
    static int threshold = 0;

    if (reset) {
        counter = period * 100;
        end = 0;
        key_up_count = 0;
        threshold = G_TX_Hold;
    } else {
        ++end;
        if (end >= counter) {
            ++key_up_count;
        }
        if (end >= counter && key_up_count >= threshold) {
            status = TRUE;
        }
    }
    return status;
}

/* 3.233 (Pi 3.232): foot switch key / unkey as before (Set_PTT, cores, client 0xBC = G_PTT). */
static void Ptt_switch_apply(int tx_mode) {
    Set_PTT(tx_mode, TRUE);
    /* 2026-11-19: real state, so a refused TX (SWR meter fault) keeps the cores in RX */
    SDRcore_recv_send_param(CMD_SET_TX_ON, G_PTT);
    SDRcore_trans_send_param(CMD_SET_TX_ON, G_PTT);
    Gui_send_param(CMD_SET_TX_SET_BY_SERVER, G_PTT);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Manage_MKII_PTT_Switch. Set_PTT. tx_mode: %d\n",
            line_number++, tx_mode);
}

/* 3.233 (Pi 3.232, Ron 2026-12-06): RADE end of over from the foot switch. The client's encoder
 * needs ~120 ms for the end-of-over frame plus its queue and trans's buffer before RF stops. */
#define RADE_EOO_HOLD_MS 600

void *Manage_MKII_PTT_Switch(void *my_parm) {
    int r = 0;
    int rade_hold = FALSE;              /* switch released, TX held for the RADE end of over */
    ULONGLONG rade_hold_until = 0;
    int tx_mode = FALSE;
    static int previous_tx_mode = 0;
    uint8_t ptt = FALSE;   /* the radio answers 1 byte */
    int read_failing = FALSE;
    int sleep_time = 20;   /* ms (delayMicroseconds = Sleep, ms); was 1. Ported from Pi b5074a0 (ms-sdr Windows, 2026-10-30) */

    while (G_all_threads_run) {
        if (G_PTT_Switch_Allow == TRUE) {
            r = usbControlMsgIN(CMD_GET_PTT, 0, 0, (char*) &ptt, sizeof (ptt));
            /* Only a good 1-byte read counts. r < 0 (USB error / timeout) used to pass
             * "if (r)" and junk in the buffer was taken as a PTT change (2026-10-24). */
            if (r != 1) {
                if (!read_failing) {
                    read_failing = TRUE;
                    print_time(0);
                    fprintf(G_fp_logfile, "[%d] Manage_MKII_PTT_Switch. CMD_GET_PTT read failed, r: %d (ignored)\n",
                            line_number++, r);
                }
            } else {
                if (read_failing) {
                    read_failing = FALSE;
                    print_time(0);
                    fprintf(G_fp_logfile, "[%d] Manage_MKII_PTT_Switch. CMD_GET_PTT read OK again\n",
                            line_number++);
                }
                tx_mode = ptt ? TRUE : FALSE;
                if (rade_hold) {
                    /* 3.233 (Pi 3.232): switch released in RADE; TX held, unkey when the time is up */
                    if (!G_PTT) {
                        rade_hold = FALSE;
                        previous_tx_mode = FALSE;
                        print_time(0);
                        fprintf(G_fp_logfile, "[%d] Manage_MKII_PTT_Switch. RADE hold dropped: TX already off\n",
                                line_number++);
                    } else if (tx_mode) {
                        rade_hold = FALSE;
                        Gui_send_param(CMD_SET_TX_SET_BY_SERVER, 1);
                        print_time(0);
                        fprintf(G_fp_logfile, "[%d] Manage_MKII_PTT_Switch. RADE hold cancelled: switch pressed again\n",
                                line_number++);
                    } else if (GetTickCount64() >= rade_hold_until) {
                        rade_hold = FALSE;
                        Ptt_switch_apply(FALSE);
                        previous_tx_mode = FALSE;
                    }
                } else if (previous_tx_mode != tx_mode) {
                    if (!tx_mode && G_PTT && G_rade_mode) {
                        /* RADE on: tell the client (0xBC 2 = ending; it sends the end-of-over
                         * frame), unkey after RADE_EOO_HOLD_MS */
                        rade_hold = TRUE;
                        rade_hold_until = GetTickCount64() + RADE_EOO_HOLD_MS;
                        Gui_send_param(CMD_SET_TX_SET_BY_SERVER, 2);
                        print_time(0);
                        fprintf(G_fp_logfile, "[%d] Manage_MKII_PTT_Switch. RADE end of over: unkey in %d ms\n",
                                line_number++, RADE_EOO_HOLD_MS);
                    } else {
                        /* The USB read above stays the Windows 1-byte check (2026-10-24). */
                        Ptt_switch_apply(tx_mode);
                        previous_tx_mode = tx_mode;
                    }
                }

            }
        }
        delayMicroseconds(sleep_time);
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Manage_MKII_PTT_Switch. NORMAL EXIT.\n",
            line_number++);
    pthread_exit(NULL);
    return (NULL);
}

void *Get_Key_Status(void *my_parm) {
    int r = 0;
    uint8_t key = FALSE;   /* the radio answers 1 byte */
    int sleep_time = 1;
    static int previous_key = FALSE;

    print_time(0);
    fprintf(G_fp_logfile, "[%d] Get_Key_Status. Polling for key down and PTT status\n",
            line_number++);
    while (G_all_threads_run) {
        if (G_TX_Inhibit == FALSE) {
            r = usbControlMsgIN(CMD_GET_KEY_DOWN, 0, 0, (char*)&key, sizeof(key));
            if (r == 1) {   /* was "if (r)": r < 0 (error) passed too */
                if (previous_key != key) {
                    previous_key = key;
                    //Spectrum_Waterfall_send_param(CMD_SET_TX_ON, key);
                    fprintf(G_fp_logfile, "[%d] Get_Key_Status. key: %d\n", line_number++, key);
                }
            }
        }
        delayMicroseconds(sleep_time);
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Get_Key_Down_Status NORMAL EXIT.  key: %d\n",
            line_number++, key);
    pthread_exit(NULL);
    return (NULL);
}

/* Transmit time limit (2026-12-22): a stuck PTT, foot switch or CAT program can't hold the radio in
 * transmit for ever. Covers everything keyed through SetModeRxTx: client PTT, TUN, CAT, foot switch,
 * VOX, calibration tunes. CW from the key or keyer is keyed inside the radio: not seen here.
 * Minutes, 0 = off. mscc.ini TX_TIME_LIMIT=10; is the start value, the client's (0xD7) replaces it. */
#define TX_LIMIT_MAX_MINUTES 60
static volatile int g_tx_limit_minutes = 10;
static volatile int g_tx_limit_keyed = FALSE;
static volatile int g_tx_limit_seconds = 0;

void Tx_limit_set(int minutes, const char *from) {
    if (minutes < 0 || minutes > TX_LIMIT_MAX_MINUTES)
        return;
    g_tx_limit_minutes = minutes;
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Tx_limit. %d minutes%s (%s)\n", line_number++, minutes,
            minutes ? "" : " = off", from);
}

/* Flusher_thread, once a second. */
void Tx_limit_tick(void) {
    char message[160];
    int minutes = g_tx_limit_minutes;
    int was_ptt, was_tune, vox;

    if (!g_tx_limit_keyed)
        return;
    g_tx_limit_seconds++;
    if (minutes == 0 || g_tx_limit_seconds < minutes * 60)
        return;
    was_ptt = G_PTT;
    was_tune = G_Tune;
    print_time(0);
    fprintf(G_fp_logfile, "[%d] Tx_limit. %d minutes reached (PTT %d, tune %d): TX off\n",
            line_number++, minutes, was_ptt, was_tune);
    vox = Vox_tx_limit();       /* VOX off, or noise at the mic keys it again */
    if (was_tune) {
        Tune_button(FALSE, FALSE);
        SDRcore_recv_send_param(CMD_SET_TX_ON, FALSE);
        SDRcore_trans_send_param(CMD_SET_TX_ON, FALSE);
    }
    if (G_PTT)
        Set_PTT(FALSE, FALSE);
    if (g_tx_limit_keyed)
        SetModeRxTx(FALSE, 0);
    Gui_send_param(CMD_SET_TX_SET_BY_SERVER, 0);
    if (!G_client_session_active)
        return;                 /* a queued message would reach the next client, hours later */
    snprintf(message, sizeof (message), "TRANSMIT TIME LIMIT\nTransmit stopped after %d minute%s.%s",
             minutes, minutes == 1 ? "" : "s", vox ? "\nVOX was switched off." : "");
    Gui_Add_Message(message);
}

int SetModeRxTx(int transmit, int tx_delay) {
    int key = 0;
    int ret = TRUE;
    int delay_time = 1;
    int wait_count = 0;

    print_time(1);
    fprintf(G_fp_logfile, "[%d] SetModeRxTx Called . transmit %d  gui_running=%d  radio_ok=%d\n",
        line_number++, transmit, (int)G_gui_running, G_transceiver_initialization_status);
    delay_time = delay_time * 1000;
    G_SetModeRxTX = transmit;
    if (!transmit)
        g_tx_limit_keyed = FALSE;
    else if (!g_tx_limit_keyed) {   /* keyed again while keyed (CAT TX; twice): the time goes on */
        g_tx_limit_seconds = 0;
        g_tx_limit_keyed = TRUE;
    }
    G_dll_active = TRUE;
    /*
     * Key Proficio over USB whenever the radio is available.
     * Previously required G_gui_running (set only on MSCC client Session_Claim),
     * which blocked WSJT / digi PTT in headless operation.
     */
    if (G_transceiver_initialization_status) {
        if (transmit == 1) {
            G_TX = TRUE;
            /* 3.243 (AF5Z): no frequency change at PTT on / off. The radio already has the transmit LO
             * (dial, or VFO B in split, no RIT) and switches to it itself (firmware 1.244). Was: the TX
             * frequency was queued here and PTT sent at once, so TX could start on the receive LO. */
            {
                /* 3.233 (Pi 3.228, Ron 2026-12-01): FCC 97.307(f)(1), FM index <= 1 below 29.0 MHz.
                 * Tell trans the FM deviation before keying: 0x83 = 2.5 kHz below 29.0 MHz,
                 * 0x82 = 5 kHz at 29.0 MHz and up (CMD_SET_TX_HICUT overload, trans 3.170).
                 * Sent at every key-up, every mode (one packet); trans uses it only in FM. */
                uint32_t tx_freq = (G_Split == FALSE) ? G_tune_freq : (uint32_t)G_Split_TX_FREQ;
                SDRcore_trans_send_param(CMD_SET_TX_HICUT, (tx_freq < 29000000) ? 0x83 : 0x82);
            }
            ret = radio_ptt(transmit, &key);
        } else {
            ret = radio_ptt(transmit, &key);
            G_TX = FALSE;
        }
        if (!G_gui_running) {
            print_time(0);
            fprintf(G_fp_logfile,
                "[%d] SetModeRxTx . headless PTT (no MSCC client session) transmit=%d\n",
                line_number++, transmit);
        }
    } else {
        print_time(0);
        fprintf(G_fp_logfile,
            "[%d] SetModeRxTx . SKIP USB PTT - transceiver not initialized\n",
            line_number++);
    }
    if (ret == FALSE) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] SetModeRxTx . FAILED key: %d, ret: %d\n",
                line_number++, key, ret);
        Radio_comms_failed("PTT", TRUE);
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] SetModeRxTx. FINISHED. wait_count: %d\n", line_number++, wait_count);
    G_dll_active = FALSE;
    return TRUE;
}

/* 3.243 (AF5Z, Ron 2026-12-18): sets BOTH LOs in the radio (firmware 1.244).
 * rx_freq  = frequency to receive on (RIT already added by freq_queue_add).
 * raw_freq = the same frequency before RIT. Transmit = raw_freq, or VFO B (G_Split_TX_FREQ) in split.
 * Receive LO -> CMD_SET_FREQ, transmit LO -> CMD_SET_RADIO_TX_FREQ (sent when it changes). The radio
 * switches between them itself at key down / PTT / TUN; CW: the radio adds the pitch to the TX LO. */
static volatile int g_resend_tx_lo = FALSE;
void Radio_resend_lo(void) {
    g_resend_tx_lo = TRUE;
    freq_queue_add(G_tune_freq);
}

static double lo_for(long freq, int transmit) {
    switch (G_mode) {
        case 'A':
            return (double) (freq + (transmit ? AM_OFFSET_TX : AM_OFFSET_RX) + G_delta_drift_int);
        case 'C':
            return (double) (freq + SSB_OFFSET + (G_CW_Offset) + G_delta_drift_int);
        default:
            return (double) (freq + SSB_OFFSET + G_delta_drift_int);
    }
}

int SetHWLO_queue(long rx_freq, long raw_freq) {
    long tune_freq = rx_freq;
    double offset_lo = 0.0;
    double tx_lo = 0.0;
    static double previous_tx_lo = -1.0;
    int status = 0;
    static long previous_freq = 0;
    long delta_freq = 0;
    byte mute_active = FALSE;
    static uint16_t previous_band = FREQ_OUT_OF_RANGE;

    if (g_radio_lost) {         /* Radio_restore sends the frequency when the radio is back */
        previous_tx_lo = -1.0;
        return FALSE;
    }

    delta_freq = (labs) ((previous_freq - tune_freq));
    if (delta_freq != 0)
        Audio_stats_busy("frequency change");   // Pi 3.195 port (TX on / off re-sends the same frequency)
    G_dll_active = TRUE;
    previous_freq = tune_freq;
    offset_lo = lo_for(tune_freq, FALSE);
    tx_lo = lo_for((G_Split && G_Split_TX_FREQ > 0) ? (long) G_Split_TX_FREQ : raw_freq, TRUE);
    if (tx_lo != previous_tx_lo || g_resend_tx_lo) {
        g_resend_tx_lo = FALSE;
        if (srSetTxFreq(tx_lo))
            previous_tx_lo = tx_lo;
    }
    /* 3.244: both LOs logged on every frequency change (TX LO sent only when it changed) */
    print_time(0);
    fprintf(G_fp_logfile, "[%d] SetHWLO_queue. RX LO: %.0f (rx %ld, RIT %d %d), TX LO: %.0f%s (split %d, raw %ld), mode %c, G_CW_Offset %d\n",
            line_number++, offset_lo, rx_freq, (int) G_Rit_Status, (int) G_Rit_Offset, tx_lo,
            (tx_lo == previous_tx_lo) ? "" : " NOT SENT", (int) G_Split, raw_freq, G_mode, G_CW_Offset);
    //Mute the Speaker when the frequency change is 100000Hz or greater. Prevents pop noise cause by PLL reset of the Si5351
    if (delta_freq >= 100000) {
        if (!G_Speaker_Mute_Status) {
            mute_active = TRUE;
            //SDRcore_recv_send_param(CMD_SET_SPEAKER_MUTE, 1);
            print_time(0);
            fprintf(G_fp_logfile, "[%d] SetHWLO_queue. CMD_SET_SPEAKER_MUTE. mute_active: %d, delta_freq %ld\n",
                    line_number++, mute_active, delta_freq);
        }
    }
    status = srSetFreq(offset_lo, 27);
    if (status == FALSE) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] SetHWLO_queue. srSetFreq . FAILED.  status: %d\n",
                line_number++, status);
        previous_tx_lo = -1.0;
        Radio_comms_failed("frequency", FALSE);
    }
    if (mute_active) {
        mute_active = FALSE;
        //SDRcore_recv_send_param(CMD_SET_SPEAKER_MUTE, 0);
        print_time(0);
        fprintf(G_fp_logfile, "[%d] SetHWLO_queue . CMD_SET_SPEAKER_MUTE . mute_active: %d, Delta Freq %ld\n",
                line_number++, mute_active, delta_freq);
    }
    G_dll_active = FALSE;
    Set_band_normal(G_tune_freq, TRUE);
    if (previous_band != G_band_normal) {
        SDRcore_trans_send_param(CMD_SET_SDR_CORE_BAND, G_band_normal);
        SDRcore_recv_send_param(CMD_SET_SDR_CORE_BAND, G_band_normal);
        previous_band = G_band_normal;
    }
    if (status != FALSE && g_recv_freq != (int) tune_freq) {     /* recv only stores it */
        g_recv_freq = (int) tune_freq;
        if (G_network_initialized)
            SDRcore_recv_send_param(CMD_SET_MAIN_FREQ, g_recv_freq);
    }
    return status;
}

long GetHWLO(void) {
    //The return value is the current LO frequency, expressed in units of Hz.
    long LOfreq;
    double pMHz;
    int ret;

    print_time(1);
    G_dll_active = TRUE;
    fprintf(G_fp_logfile, "[%d] GetHWLO Called.\n", line_number++);
    print_time(0);
    ret = srGetFreq(&pMHz);
    LOfreq = (long) pMHz;
    print_time(0);
    fprintf(G_fp_logfile, "[%d] GetHWLO Called-> LOfreq: %ld\n", line_number++, LOfreq);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] GetHWLO Called-> Finished\n", line_number++);
    G_dll_active = FALSE;
    return LOfreq; //LOfreq;
}

void ModeChanged(char mode) {
    int status = 0;
    long t = 0;
    static int signal_sent = 0;

    Audio_stats_busy("mode change");   // Pi 3.195 port
    print_time(0);
    fprintf(G_fp_logfile, "[%d] ModeChanged. mode: %c,G_calibrating: %d. STARTED\n", line_number++, mode, G_calibration_mode);
    //Disable mode setting if the application is in Power Calibration mode.  
    //Power Calibration has control of the Proficio
    /* 3.188: during I/Q calibration the radio mode is still set (power calibration keeps
     * control). A radio left in CW ignores TX on (Geminus: TX_Main only runs out of CW),
     * so TX I/Q from CW never transmitted. */
    if (!G_calibration_mode || G_iq_cal_active) {
        G_dll_active = TRUE;
        status = Radio_send_parameters(SET_CW_MODE, mode, 1);
        Sleep(50);
        print_time(0);
        fprintf(G_fp_logfile, "[%d] ModeChanged. mode: %c, Return Status: %d\n", line_number++, mode, status);
        if (status > 0) {
            G_mode = mode;
            freq_queue_add(G_tune_freq);
        } else {
            print_time(0);
            fprintf(G_fp_logfile, "[%d] ModeChanged. Call to usbControlMsgOUT Failed . status: %d\n", line_number++, status);
            /* Still remember requested mode for startup.ini (3.202, as Pi) */
            G_mode = mode;
        }
        Cw_carrier_mode(G_mode);   /* 3.237: CW carrier on in CW only (CW_CARRIER=1) */
        /* Persist mode (and current freq) so the next start matches GUI / CAT mode (3.202, as Pi) */
        Update_Startup(G_tune_freq, G_mode);
        print_time(0);
        fprintf(G_fp_logfile, "[%d] ModeChanged. FINISHED (startup.ini MODE=%c)\n",
            line_number++, G_mode);
        G_dll_active = FALSE;
    }
}


int static Start_Key_status_thread() {
    int status = TRUE;
    long thread_arg = 0;

    print_time(0);
    fprintf(G_fp_logfile, "[%d] main. Starting Start_Key_PTT_status_thread thread \n", line_number++);
    G_Get_Key_Status_rc = pthread_create(&G_Get_Key_Status_thread, NULL, Get_Key_Status, (void *) thread_arg);
    if (G_Get_Key_Status_rc) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main. Start G_Get_Key_Down_Status_thread thread failed, return code from pthread_create() is %d\n",
                line_number++, G_Get_Key_Status_rc);
        status = -1;
    } else {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main.  G_Get_Key_Down_Status_thread Started, return code from pthread_create() is %d\n",
                line_number++, G_Get_Key_Status_rc);
    }
    return status;
}
int static Start_check_temperature_thread() {
    int status = TRUE;
    long thread_arg = 0;

    print_time(0);
    fprintf(G_fp_logfile, "[%d] main . Starting Check_temperature thread \n", line_number++);
    G_Check_temperature_rc = pthread_create(&G_Check_temperature_thread, NULL, Check_temperature, (void *) thread_arg);
    if (G_Check_temperature_rc) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main . Start Check_temperature thread failed, return code from pthread_create() is %d\n",
                line_number++, G_Check_temperature_rc);
        status = -1;
    } else {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main . Start Check_temperature thread Started, return code from pthread_create() is %d\n",
                line_number++, G_Check_temperature_rc);
    }
    return status;
}
int static Start_PTT_thread() {
    long t = 0;
    int status = 1;

    print_time(0);
    fprintf(G_fp_logfile, "[%d] main. Starting Start_PTT_thread thread \n", line_number++);
    G_PTT_rc = pthread_create(&G_PTT_thread, NULL, Manage_MKII_PTT_Switch, (void *) t);
    if (G_PTT_rc) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main. Start Start_PTT_thread thread failed, return code from pthread_create() is %d\n",
                line_number++, G_PTT_rc);
        status = -1;
    } else {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main. Start Start_PTT_thread thread Started, return code from pthread_create() is %d\n",
                line_number++, G_PTT_rc);
    }
    return status;
}
int static Start_Message_thread() {
    long t = 0;
    int status = 1;

    print_time(0);
    fprintf(G_fp_logfile, "[%d] main . Starting Gui_send_message thread \n", line_number++);
    G_Message_rc = pthread_create(&G_Message_thread, NULL, Gui_send_message, (void *) t);
    if (G_Message_rc) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main . Start Gui_send_message thread failed, return code: %d\n",
                line_number++, G_Message_rc);
        status = -1;
    } else {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main . Start Gui_send_message thread Started, return code: %d\n",
                line_number++, G_Message_rc);
    }
    return status;
}
int static Start_Threads() {
    long t = 0;
    int status = 1;
    //int check_status = 1;
    int meter_check_limit = 0;
    char message[PATH_MAX] = {0};

    print_time(1);
    fprintf(G_fp_logfile, "[%d] main. Start_Threads CALLED, \n", line_number++);
    status = Start_Message_thread();

    print_time(0);
    fprintf(G_fp_logfile, "[%d] main. Starting Flusher_thread \n", line_number++);
    G_Flusher_thread_rc = pthread_create(&G_Flusher_thread, NULL, Flusher_thread, (void *) t);
    if (G_Flusher_thread_rc) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main. Start Flusher_thread thread failed, return code from pthread_create() is %d\n", line_number++,
                G_Flusher_thread_rc);
        status = -1;
    } else {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main. Start Flusher_thread thread started, return code from pthread_create() is %d\n", line_number++,
                G_Flusher_thread_rc);
    }

    status = Start_check_temperature_thread();
    /* WiFi SWR meter: UDP JSON -> GUI F/R/SWR (mscc.ini SWR_METER=), Pi port 2026-11-10 */
    Start_swr_wifi_meter_thread();
    //Init_I2C_Controls();

    /*if (G_pcb_version != GEMINUS) {
        check_status = Check_i2c_devices();
        //if (G_METER_attached == TRUE) {
        //    print_time(0);
        //    fprintf(G_fp_logfile, "[%d] Start_Device_Threads. Start_meter_thread \n", line_number++);
        //    status = Start_meter_thread();
        //}

        //if (G_MASTER_CONTROLLER_attached == TRUE) {
        //    status = Start_master_controller_thread();
        //    Sleep(2000);
        //}
        if (G_MFC_attached == TRUE) {
            status = Start_MFC_thread();
            if (status == 1) {
                Sleep(2000);
                if (G_Display_attached == TRUE) {
                    Start_Display_thread();
                    Sleep(2000);
                }
            }
        }
        //if (G_SOLIDUS_TEMP_SENSOR_attached == TRUE) {
        //    status = Start_Solidus_Temperature_thread();
        //    Sleep(2000);
        //}

        //if (G_IQBD_attached == TRUE) {
        //    status = Start_iqbd_thread();
        //    Sleep(2000);
        //}
        //if (G_CURRENT_SENSOR_attached == TRUE) {
        //    status = Start_Bias_thread();
        //    Sleep(2000);
        //}
    }*/
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main. Starting Command Interface Thread \n", line_number++);
    G_CW_Command_Interface_rc = pthread_create(&G_CW_Command_Interface_thread, NULL, Command_Processor, (void *) t);
    if (G_CW_Command_Interface_rc) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main. Start Command_Interface thread failed, return code from pthread_create() is %d\n",
                line_number++, G_CW_Command_Interface_rc);
        //MessageBoxA(NULL,"Command Interface Thread Startup Failed. main will now exit", "main", MB_OK);
        status = -1;
    } else {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main. Start Command_Interface thread Started, return code from pthread_create() is %d\n",
                line_number++, G_CW_Command_Interface_rc);
    }
    Sleep(2000);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main. Starting Freq_Dequeue_thread \n", line_number++);
    G_Freq_Queue_rc = pthread_create(&G_Freq_Queue_thread, NULL, Freq_Dequeue_thread, (void *) t);
    if (G_Freq_Queue_rc) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main. Start Freq_Dequeue_thread thread failed, return code from pthread_create() is %d\n",
                line_number++, G_Freq_Queue_rc);
        status = -1;
    } else {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main. Start Freq_Dequeue_thread thread Started, return code from pthread_create() is %d\n",
                line_number++, G_Freq_Queue_rc);
    }
    /* Not started (Pi b5074a0): it only logged CMD_GET_KEY_DOWN, nothing used it, and it
     * added a USB control read every 1 ms. */
    /* Start_Key_status_thread(); */
    (void)Start_Key_status_thread;
    Sleep(1000);
    /* MKII rear PTT sense (CMD_GET_PTT). Legacy: PROFICIO-MKII=0 in mscc.ini */
    if (G_proficio_mkii) {
        Start_PTT_thread();
    } else {
        print_time(0);
        fprintf(G_fp_logfile,
            "[%d] main. Start_PTT_thread SKIPPED (PROFICIO-MKII=0 / legacy)\n",
            line_number++);
    }
    Sleep(1000);
    Start_Serial_Port();
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main. Start_Threads FINISHED \n\n", line_number++);
    G_Threads_Started = TRUE;
    return (status);
}

/* 2026-11-19 (Pi fb60810e): version tag for mscc status, which reads it from the file.
 * Same text in the log. VERSION_MINOR is the auto-incremented build number. */
#define MSCC_VSTR_(x) #x
#define MSCC_VSTR(x) MSCC_VSTR_(x)
static const char mscc_version_tag[] =
    "MSCC-VERSION ms-sdr " MSCC_VSTR(VERSION_MAJOR) "." MSCC_VSTR(VERSION_MINOR);

int main(int argc, char **argv) {
    int status;
    int ret_status;
    uint8_t mode;
    long t = 0;
    long gui_t = 0;
    long thread_arg = 0;
    int completion_status = TRUE;
    int dir_configured = 0;
    //char *message;
    time_t random_time;

    ret_status = Open_log_file(dir_configured);
    if (!ret_status) {
        Stop_all(0, STOP_LOGFILE_FAILED);
        exit(1);
    }
    //G_main_pid = getpid();
    srand((unsigned) time(&random_time));
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main starting . Compile Date %s, Compile Time %s \n", line_number++,
            COMPILE_DATE, COMPILE_TIME);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main . %s\n", line_number++, mscc_version_tag);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main . Calling: Get_serial_number \n", line_number++);
    //G_serial_number_success = Get_serial_number(); //Disable call to Get_serial_number()

    print_time(0);
    fprintf(G_fp_logfile, "[%d] main . Calling: srOpen . USB VID: %X, USB PID %X \n", line_number++, MULTUS_VID, MULTUS_PID);
    srOpen(MULTUS_VID, MULTUS_PID, (TCHAR *)"", (TCHAR * )"", (TCHAR *)"", -1, &status);
    if (!status) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main . Open USB ***FAILED***, Status: %d\n", line_number++, status);
        G_transceiver_initialization_status = FALSE;
        Stop_all(0, STOP_PROFICIO);
    } else {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main . Calling srGetVersion\n", line_number++);
        ret_status = srGetVersion(&G_major_version, &G_minor_version);
        if (ret_status) {
            print_time(0);
            fprintf(G_fp_logfile, "[%d] main . srGetVersion returned Transceiver Firmware Version: %d.%d \n",
                    line_number++, G_major_version, G_minor_version);
            G_firmware_type = (G_minor_version >= FIRMWARE_PSOC_MINOR_MIN ||
                                G_major_version == FIRMWARE_MAJOR_GEMINUS_MKII ||
                                G_major_version == FIRMWARE_MAJOR_GEMINUS_LEGACY) ? FIRMWARE_TYPE_PSOC
                                                                          : FIRMWARE_TYPE_STM32;
            print_time(0);
            fprintf(G_fp_logfile, "[%d] main . Firmware type: %s (minor %d)\n", line_number++,
                    G_firmware_type == FIRMWARE_TYPE_PSOC ? "PSoC" : "STM32", G_minor_version);
            Factory_seed_live_inis();
            if (G_major_version >= MULTUS_MAJOR_VERSION_119 && G_minor_version >= MULTUS_MINOR_VERSION_81) {
                print_time(0);
                fprintf(G_fp_logfile, "[%d] main . Firmware OK. \n", line_number++);
            } else {
                print_time(0);
                fprintf(G_fp_logfile, "[%d] main. Invalid firmware. ***main WILL NOT FUNCTION***\n",
                        line_number++);
                G_transceiver_initialization_status = FALSE;
                Stop_all(0, STOP_PROFICIO_VERSION);
            }
        } else {
            print_time(0);
            fprintf(G_fp_logfile, "[%d] main . Called to srGetVersion ***FAILED***, Status: %d \n", line_number++, ret_status);
            G_transceiver_initialization_status = FALSE;
            Stop_all(0, STOP_PROFICIO);
        }
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main . Sending Si5351 DLL . Calling usbControlMsgOUT \n", line_number++);
    mode = SI5351_DLL;
    status = Radio_send_parameters(SET_DLL_VERSION, SI5351_DLL, 1);
    Sleep(10);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main . Sending Si5351 DLL . Finished-> mode: %d, status: %d\n", line_number++, mode, status);
    if (status < 0) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main . Send Si5351 DLL . Failed-> mode: %d, status: %d\n", line_number++, mode, status);
        G_transceiver_initialization_status = FALSE;
        Stop_all(0, STOP_PROFICIO);
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main . Calling get_cw_params \n", line_number++);
    get_cw_params();
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main . Calling initialize_msccs \n", line_number++);
    initialize_mscc();
    
    /* power_cal.ini and amplifier_cal.ini are owned by sdrcore-trans.
     * amplifier.ini is unused. */
    Sleep(10);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main. Calling User_Controls_Init \n", line_number++);
    User_Controls_Init();
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main. Waiting for network to initialize \n", line_number++);
    if (G_transceiver_initialization_status == FALSE) {
        Sleep(3000);
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main. Transceiver Initialization Failed\n", line_number++);
        Stop_all(0, STOP_PROFICIO);
    }
    if (completion_status == FALSE) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main. main initialization failed.  Terminating\n", line_number++);
        Gui_send_param(CMD_SET_STOP, 0);
        Stop_all(1, 0);
    }
    //wiringPiSetupSys();
    status = Start_Threads();
    if (status < 0) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main. Threads Start FAILED\n", line_number++);
        Stop_all(0, STOP_THREADS_START_FAILED);
    }
    /*
     * Headless: wait briefly for Command_Interface to set G_network_initialized,
     * then push user_controls + startup.ini to cores/rig without a client.
     */
    {
        int wait_i;
        for (wait_i = 0; wait_i < 50 && !G_network_initialized; wait_i++) {
            Sleep(100);
        }
        if (G_network_initialized) {
            print_time(0);
            fprintf(G_fp_logfile,
                "[%d] main. Network ready - reload cal if a live file was replaced, then Apply_Appliance_Startup\n",
                line_number++);
            Radio_cal_startup_load("startup");
            Cw_carrier_startup();   /* cw-carrier: off unless mscc.ini CW_CARRIER=1 */
            Apply_Appliance_Startup();
        } else {
            print_time(0);
            fprintf(G_fp_logfile,
                "[%d] main. WARNING: network not ready - appliance startup deferred to client connect\n",
                line_number++);
        }
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main. Calling initialize_keyer\n", line_number++);
    initialize_keyer();
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main. initialize_keyer FINISHED.\n", line_number++);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main. Initializing FINISHED\n", line_number++);
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main. Running \n", line_number++);

    while (G_main_thread_run) {
        Sleep(G_thread_sleep_time);
    }
    print_time(0);
    fprintf(G_fp_logfile, "[%d] main. NORMAL EXIT \n", line_number++);
    if (G_Shutdown_Status == STOP_SHUTDOWN) {
        print_time(0);
        fprintf(G_fp_logfile, "[%d] main. G_Shutdown_Status = STOP_SHUTDOWN \n", line_number++);
        if (G_fp_logfile != NULL) {
            fflush(G_fp_logfile);
            fclose(G_fp_logfile);
        }
        Sleep(3000);
    }
    if (G_fp_logfile != NULL) {
        fflush(G_fp_logfile);
        fclose(G_fp_logfile);
    }
    return TRUE;
}

