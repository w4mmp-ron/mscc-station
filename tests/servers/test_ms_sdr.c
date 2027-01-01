/*
 * ms-sdr: the real command loop and log-flusher (client watchdog) over UDP on test ports, with a
 * fake radio and fake cores. Sleep() is shortened, so the ~15-30 s client timeout takes < 1 s.
 */
#include "extern.h"
#include "usbavrcmd.h"
#include "check.h"
#include <ifaddrs.h>
#include <net/if.h>
#include <sys/stat.h>
#include <math.h>

extern volatile int fake_ptt, fake_footswitch;
extern void *Flusher_thread(void *t);
extern void *Freq_Dequeue_thread(void *t);
extern volatile int fake_usb_down, fake_radio_off, fake_refuse, fake_reopens, fake_sent[256];
extern int Radio_lost(void);
extern void Parse_mscc_record(char *record);
extern int message_queue_dequeue(char *buffer);
static void put_file(const char *name, const char *text);
extern void *Manage_MKII_PTT_Switch(void *p);
extern int G_client_session_active;
extern uint8_t G_check_bias;
extern uint8_t G_PTT_Switch_Allow;
#define P_MS 28888
#define P_RX 29000
#define P_TX 29200
#define P_GUI 28889

/* ---- time: Sleep(n) runs 25 x faster ---- */
void __real_Sleep(unsigned long ms);
void __wrap_Sleep(unsigned long ms) { usleep(ms * 1000 / 25 + 1); }
static volatile int stopped;
void __wrap_Stop_all(uint8_t a, uint8_t b) { (void)a; stopped = 100 + b; }
static void ms(int n) { usleep((useconds_t)n * 1000); }

/* ---- fake cores ---- */
static volatile int core_tx[2] = { -1, -1 }, core_packets[2];
static volatile int core_alc[2];
static volatile int core_freq, core_freqs, core_repeats;     /* recv: receive frequency; repeats = right after a keep-alive */
/* recv, FREQ CAL. core_cal_answer: 0 none, 1 good, 2 too weak, 3 not steady, 4 as an older recv.
 * core_xtal: the correction (hundredths of a ppm) this radio really needs; the carrier is off by what is missing. */
static volatile int core_cal_answer, core_xtal, core_cal_req, core_cal_reqs, core_cal_extra;
static double core_cal_offset(void);
static volatile int core_mode[2], core_band[2], core_cal_power = -1, core_cal_done;
static int udp(const char *ip, int port)
{
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in a = { 0 };
    struct timeval tv = { 0, 100000 };
    a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = inet_addr(ip);
    if (bind(s, (struct sockaddr *)&a, sizeof a)) { perror("bind"); exit(2); }
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    return s;
}
static void *core_thread(void *arg)
{
    int i = (int)(long)arg, s = udp("127.0.0.1", i ? P_TX : P_RX);
    unsigned char b[2048]; int last = -1, before;
    for (;;) {
        int n = recv(s, b, sizeof b, 0);
        if (n < 2) continue;
        core_packets[i]++;
        before = last; last = b[0];
        if (b[0] == CMD_SET_TX_ON) core_tx[i] = b[1];
        if (b[0] == CMD_SET_MAIN_MODE) core_mode[i] = b[1];
        if (b[0] == CMD_SET_MAIN_FREQ && i == 0) { int f; memcpy(&f, b + 1, 4); core_freq = f; if (before == CMD_SET_KEEP_ALIVE) core_repeats++; else core_freqs++; }
        if (b[0] == CMD_SET_SDR_CORE_BAND) core_band[i] = b[1] | b[2] << 8;
        if (b[0] == CMD_SET_BAND_POWER_POWER) core_cal_power = b[1] | b[2] << 8;
        if (b[0] == CMD_SET_CALIBRATION_FINISHED) core_cal_done++;
        if (i == 0 && b[0] == CMD_SET_CALIBRATION_START) {
            unsigned char r[8] = { CMD_SET_CALIBRATION_DATA }; int req, off, a;
            struct sockaddr_in m = { 0 };
            memcpy(&req, b + 1, 4); core_cal_req = req; core_cal_reqs++;
            m.sin_family = AF_INET; m.sin_port = htons(P_MS); m.sin_addr.s_addr = inet_addr("127.0.0.1");
            ms(60); a = core_cal_answer;
            off = (int)floor((core_cal_offset() + core_cal_extra) * 1000 + 0.5);
            memcpy(r + 1, &off, 4); r[5] = 45; r[6] = req >> 24 & 15; r[7] = (unsigned char)a;
            if (a == 4) { r[0] = CMD_SET_CAL_DATA_PROCESSED; r[1] = 1; }
            if (a) sendto(s, r, a == 4 ? 5 : 8, 0, (struct sockaddr *)&m, sizeof m);
        }
    }
    return NULL;
}

/* ---- client ---- */
static void put(int s, int op, int value)
{
    unsigned char b[3] = { (unsigned char)op, value & 0xff, (value >> 8) & 0xff };
    struct sockaddr_in a = { 0 };
    a.sin_family = AF_INET; a.sin_port = htons(P_MS); a.sin_addr.s_addr = inet_addr("127.0.0.1");
    sendto(s, b, 3, 0, (struct sockaddr *)&a, sizeof a);
}
static void put_to(int s, const char *ip, int op, int value)
{
    unsigned char b[3] = { (unsigned char)op, value & 0xff, (value >> 8) & 0xff };
    struct sockaddr_in a = { 0 };
    a.sin_family = AF_INET; a.sin_port = htons(P_MS); a.sin_addr.s_addr = inet_addr(ip);
    sendto(s, b, 3, 0, (struct sockaddr *)&a, sizeof a);
}
static int seen[256];
static int listen_for(int s, int millis)      /* counts opcodes; returns packets */
{
    unsigned char b[4096]; int n, total = 0;
    struct timespec t0, t;
    memset(seen, 0, sizeof seen);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    do {
        n = recv(s, b, sizeof b, 0);
        if (n > 0) { seen[b[0]]++; total++; }
        clock_gettime(CLOCK_MONOTONIC, &t);
    } while ((t.tv_sec - t0.tv_sec) * 1000 + (t.tv_nsec - t0.tv_nsec) / 1000000 < millis);
    return total;
}
#define WAIT(cond, millis) ({ int w_ = (millis); while (!(cond) && w_ > 0) { ms(5); w_ -= 5; } !!(cond); })
static volatile int alive;          /* the client's 4 x per second keep-alive */
static void *alive_thread(void *arg)
{ for (;;) { if (alive) put((int)(long)arg, CMD_SET_KEEP_ALIVE, 1); ms(10); } return NULL; }
static void connect_client(int s)
{
    alive = 1;
    put(s, CMD_CHECK_GUI_STATUS, 1);
    if (!WAIT(G_client_session_active, 2000)) { printf("no session\n"); exit(2); }
    listen_for(s, 300);
}
static void leave(int s)
{
    alive = 0;
    put(s, CMD_CHECK_GUI_STATUS, 0);
    WAIT(!G_client_session_active, 2000);
    ms(60);
}
static int all_rx(void)
{ return fake_ptt == 0 && !G_PTT && !G_Tune && core_tx[0] == 0 && core_tx[1] == 0; }
static void force_rx(void)
{
    G_check_bias = FALSE;
    fake_footswitch = 0;
    ms(30);
    if (G_Tune) Tune_button(FALSE, FALSE);
    Set_PTT(FALSE, FALSE);
    ms(30);
}
static char lan_ip[64];
static void find_lan_ip(void)
{
    struct ifaddrs *l, *i;
    if (getifaddrs(&l)) return;
    for (i = l; i; i = i->ifa_next)
        if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && !(i->ifa_flags & IFF_LOOPBACK) && !lan_ip[0])
            strcpy(lan_ip, inet_ntoa(((struct sockaddr_in *)i->ifa_addr)->sin_addr));
    freeifaddrs(l);
}

/* ---- C1: a client that goes away must not leave the radio in transmit ---- */
static void lost_client(int c)
{
    static const struct { const char *name; int op; } key[] = {
        { "PTT", CMD_SET_TX_ON }, { "TUN", CMD_SET_RIG_TUNE }, { "power cal tune", CMD_CALIBRATION_TUNE },
    };
    unsigned i; int silent;
    for (i = 0; i < 3; i++)
        for (silent = 0; silent < 2; silent++) {
            connect_client(c);
            put(c, key[i].op, 1);
            CHECK(WAIT(fake_ptt == 1, 1000), "client %s keys the radio", key[i].name);
            if (silent) {
                alive = 0;
                CHECK(WAIT(!G_client_session_active, 5000), "silent client: session released");
            } else
                leave(c);
            CHECK(WAIT(all_rx(), 500), "%s, client %s: radio and both cores back in receive (ptt %d, cores %d %d)",
                  key[i].name, silent ? "goes silent" : "leaves", fake_ptt, core_tx[0], core_tx[1]);
            force_rx();
        }
    connect_client(c);
    put(c, IQ_CALIBRATION_RX_TX, 1); put(c, IQ_CALIBRATION_TUNE, 1);
    if (WAIT(fake_ptt == 1, 500)) {
        leave(c);
        CHECK(WAIT(all_rx(), 500), "I/Q cal tune, client leaves: back in receive");
    } else { leave(c); CHECK(0, "I/Q cal tune did not key"); }
    force_rx();
}
static void other_keys_kept(int c)
{
    connect_client(c);
    Set_PTT(TRUE, FALSE);                       /* what CAT TX; does (comm-port.c) */
    leave(c);
    CHECK(fake_ptt == 1 && G_PTT, "CAT transmit goes on when the client leaves");
    force_rx();

    connect_client(c);
    fake_footswitch = 1;
    CHECK(WAIT(fake_ptt == 1, 1000), "foot switch keys");
    leave(c);
    CHECK(fake_ptt == 1 && G_PTT, "foot switch transmit goes on when the client leaves");
    force_rx();

    connect_client(c);
    put(c, CMD_SET_TX_ON, 1); WAIT(fake_ptt == 1, 1000); ms(40);
    Set_PTT(TRUE, FALSE);
    leave(c);
    CHECK(fake_ptt == 1, "client PTT taken over by CAT: goes on when the client leaves");
    force_rx();

    connect_client(c);
    put(c, CMD_SET_TX_ON, 1); WAIT(fake_ptt == 1, 1000);
    put(c, CMD_SET_TX_ON, 0);
    CHECK(WAIT(all_rx(), 1000), "client PTT off works");
    leave(c);
    CHECK(all_rx() && G_PTT_Switch_Allow == TRUE, "foot switch allowed again after the client left");
}

/* ---- H5: TUNE off is never refused ---- */
static void tune_off(int c)
{
    connect_client(c);
    put(c, CMD_SET_RIG_TUNE, 1); WAIT(fake_ptt == 1, 1000);
    put(c, CMD_GET_POTENTIA_BIAS, 1); WAIT(G_check_bias, 1000);
    put(c, CMD_SET_RIG_TUNE, 0);
    CHECK(WAIT(all_rx(), 1000), "TUN off during a bias check unkeys (ptt %d)", fake_ptt);
    put(c, CMD_SET_RIG_TUNE, 1); ms(100);
    CHECK(fake_ptt == 0, "TUN on during a bias check is still refused");
    put(c, CMD_SET_RIG_TUNE, 0);
    put(c, CMD_GET_POTENTIA_BIAS, 0); ms(50);
    leave(c); force_rx();
}

/* ---- transmit time limit: 1 minute = 60 ticks = about 2.5 s here ---- */
static void tx_limit(int c)
{
    char rec[40], text[4200];
    connect_client(c); put(c, CMD_TX_TIME_LIMIT, 1); ms(50);
    while (message_queue_dequeue(text)) ;
    put(c, CMD_SET_TX_ON, 1);
    CHECK(WAIT(fake_ptt == 1, 1000), "client PTT keys"); ms(1500);
    CHECK(fake_ptt == 1, "still transmitting before the limit");
    put(c, CMD_SET_TX_ON, 0); WAIT(fake_ptt == 0, 1000); put(c, CMD_SET_TX_ON, 1); ms(1500);
    CHECK(fake_ptt == 1, "a break starts the time again");
    listen_for(c, 1);
    CHECK(WAIT(all_rx(), 2500), "PTT: back in receive at the limit (ptt %d, cores %d %d)", fake_ptt, core_tx[0], core_tx[1]);
    listen_for(c, 200);
    CHECK(seen[CMD_SET_TX_SET_BY_SERVER], "client is told: transmit off");
    CHECK(message_queue_dequeue(text) && !strcmp(text, "TRANSMIT TIME LIMIT\nTransmit stopped after 1 minute."), "and gets the message");
    put(c, CMD_SET_TX_ON, 0); ms(30); put(c, CMD_SET_TX_ON, 1);
    CHECK(WAIT(fake_ptt == 1, 1000), "PTT works again afterwards");
    put(c, CMD_SET_TX_ON, 0); WAIT(all_rx(), 1000);

    put(c, CMD_SET_RIG_TUNE, 1); WAIT(fake_ptt == 1, 1000);
    CHECK(WAIT(all_rx(), 4000), "TUN: back in receive at the limit");
    force_rx();

    fake_footswitch = 1; WAIT(fake_ptt == 1, 1000);
    CHECK(WAIT(all_rx(), 4000), "stuck foot switch: back in receive at the limit"); ms(500);
    CHECK(all_rx(), "and it stays in receive while the switch is stuck");
    fake_footswitch = 0; ms(50); fake_footswitch = 1;
    CHECK(WAIT(fake_ptt == 1, 1000), "released and pressed again: keys");
    force_rx();

    put(c, CMD_VOX, 0x0101); ms(30); put(c, CMD_VOX, 0x1000);
    CHECK(WAIT(fake_ptt == 1, 1000), "VOX keys");
    CHECK(WAIT(all_rx(), 4000), "VOX: back in receive at the limit");
    put(c, CMD_VOX, 0x1000); ms(100);
    CHECK(all_rx(), "VOX is off then: noise does not key it again");
    while (message_queue_dequeue(text) && !strstr(text, "VOX was")) ;
    CHECK(strstr(text, "VOX was switched off") != NULL, "and the message says so");

    Set_PTT(TRUE, FALSE); ms(1500); Set_PTT(TRUE, FALSE);
    CHECK(WAIT(all_rx(), 1800), "CAT that sends TX again does not get more time");
    leave(c); ms(100);
    while (message_queue_dequeue(text)) ;
    Set_PTT(TRUE, FALSE);
    CHECK(WAIT(all_rx(), 4000), "works with no client connected");
    ms(50); CHECK(!message_queue_dequeue(text), "no old message left for the next client");

    connect_client(c); put(c, CMD_TX_TIME_LIMIT, 0); ms(50);
    put(c, CMD_SET_TX_ON, 1); ms(4000);
    CHECK(fake_ptt == 1, "0 = no limit");
    strcpy(rec, "TX_TIME_LIMIT=1;\n"); Parse_mscc_record(rec);
    CHECK(WAIT(all_rx(), 1000), "limit from mscc.ini");
    leave(c); force_rx();
    strcpy(rec, "TX_TIME_LIMIT=10;\n"); Parse_mscc_record(rec);
}

/* ---- H4: a client lost during a calibration ---- */
static void put4(int s, int op, int value)
{
    unsigned char b[5] = { (unsigned char)op };
    struct sockaddr_in a = { 0 };
    memcpy(b + 1, &value, 4);
    a.sin_family = AF_INET; a.sin_port = htons(P_MS); a.sin_addr.s_addr = inet_addr("127.0.0.1");
    sendto(s, b, 5, 0, (struct sockaddr *)&a, sizeof a);
}
static void operate(int c, int freq, int mode)
{
    connect_client(c);
    put(c, CMD_SET_VFO, 0); put4(c, CMD_SET_MAIN_FREQ, freq); put(c, CMD_SET_MAIN_MODE, mode); ms(60);
}
#define BACK_TO(freq, letter, number, band) (G_tune_freq == (freq) && G_mode == (letter) && !G_calibration_mode && \
    !G_iq_cal_active && core_mode[0] == (number) && core_mode[1] == (number) && core_band[0] == (band) && core_band[1] == (band))
static void lost_in_calibration(int c)
{
    int i;
    put_file("power_cal.ini", "RECORD=5,POWER_LEVEL=55;\n");
    for (i = 0; i < 2; i++) {
        operate(c, 7123000, MODE_LSB);
        put(c, CMD_SET_BAND_POWER_BAND, 20); put4(c, CMD_SET_MAIN_FREQ, 14210000);
        put(c, CMD_SET_MAIN_MODE, MODE_TUNE); put(c, CMD_CALIBRATION_TUNE, 1); put(c, CMD_SET_BAND_POWER_POWER, 7);
        CHECK(WAIT(core_cal_power == 7 && fake_ptt == 1, 1000), "power calibration runs");
        if (i) { alive = 0; WAIT(!G_client_session_active, 5000); ms(100); } else leave(c);
        CHECK(WAIT(BACK_TO(7123000, 'L', MODE_LSB, 40), 1000), "client %s: back to 7.123 LSB (%u %c, cores %d %d)",
              i ? "goes silent" : "leaves", G_tune_freq, G_mode, core_mode[0], core_mode[1]);
        CHECK(core_cal_power == 55 && all_rx(), "saved power value in use again (%d), receive", core_cal_power);
    }

    operate(c, 7123000, MODE_CW);
    for (i = 0; i < 2; i++) {       /* two bands, as the client sends it */
        put4(c, CMD_SET_MAIN_FREQ, i ? 21225000 : 14175000);
        put(c, IQ_CALIBRATION_RX_TX, 1); put(c, CMD_SET_IQ_BAND, i ? 15 : 20); ms(60);
    }
    put(c, IQ_CALIBRATION_RX_TX, 1); put(c, CMD_SET_MAIN_MODE, MODE_TUNE); put(c, IQ_CALIBRATION_TUNE, 1);
    CHECK(WAIT(fake_ptt == 1, 1000), "TX I/Q calibration runs");
    leave(c);
    CHECK(WAIT(BACK_TO(7123000, 'C', MODE_CW, 40), 1000) && all_rx(), "back to 7.123 CW (%u %c)", G_tune_freq, G_mode);

    operate(c, 7123000, MODE_LSB);
    put(c, CMD_SET_BAND_POWER_BAND, 20); put4(c, CMD_SET_MAIN_FREQ, 14210000); ms(60);
    put(c, CMD_SET_VFO, 0); put4(c, CMD_SET_MAIN_FREQ, 7123000); put(c, CMD_SET_MAIN_MODE, MODE_LSB); ms(60);
    put4(c, CMD_SET_MAIN_FREQ, 3777000); ms(60);
    leave(c);
    CHECK(G_tune_freq == 3777000, "calibration ended normally: later tuning is not undone (%u)", G_tune_freq);

    operate(c, 10000000, MODE_AM);
    put(c, CMD_START_CALIBRATE, 1); ms(200);
    i = core_cal_done;
    leave(c);
    CHECK(WAIT(core_cal_done > i, 1000), "frequency calibration is stopped");
    CHECK(WAIT(G_tune_freq == 10000000 && G_mode == 'A', 1000), "back to 10 MHz AM (%u %c)", G_tune_freq, G_mode);
    force_rx();
}

static void send_frequencies(void)      /* the thread that sends the frequency to the radio, once */
{ static int on; pthread_t t; if (!on++) pthread_create(&t, NULL, Freq_Dequeue_thread, NULL); }

/* ---- frequency calibration: the correction reaches the radio ---- */
extern volatile int fake_ppm_int, fake_ppm_dec, fake_ppm_late, fake_ppm_sets;
extern volatile long fake_lo, fake_real_lo;
extern void fake_radio_ppm(int ppm);
#define RADIO_PPM (fake_ppm_int * 100 + fake_ppm_dec)
extern int G_cal_time_limit;
static double core_cal_offset(void)     /* where the radio really is */
{ return fake_lo - fake_real_lo - fake_lo / 1e6 * core_xtal / 100; }
static int said(int s, int op, int *value, int millis)      /* next packet with this opcode */
{
    unsigned char b[4096]; int n;
    for (; millis > 0; millis -= 5) {
        while ((n = recv(s, b, sizeof b, MSG_DONTWAIT)) > 0)
            if (b[0] == op) { *value = 0; memcpy(value, b + 1, n >= 5 ? 4 : 2); if (n < 5) *value = (short)*value; return 1; }
        ms(5);
    }
    return 0;
}
/* everything the client is told about a run, until the last message (0x6B) */
static struct { int status, delta, ppm, error, new_ppm, db, reason; } told;
static int hear_result(int s)
{
    unsigned char b[4096]; int n, v, t;
    memset(&told, 0, sizeof told); told.status = told.reason = -1; told.new_ppm = told.error = 99999;
    for (t = 0; t < 4000; t += 5, ms(5))
        while ((n = recv(s, b, sizeof b, MSG_DONTWAIT)) > 0) {
            if (n < 5) continue;
            memcpy(&v, b + 1, 4);
            if (b[0] == CMD_SET_CAL_SET_FINE) told.ppm = v;
            if (b[0] == CMD_SET_CALIBRATION_FINISHED) told.status = v;
            if (b[0] == CMD_SERVER_REPORT && b[1] == SERVER_REPORT_CAL_ERROR) told.error = v >> 8;
            if (b[0] == CMD_SERVER_REPORT && b[1] == SERVER_REPORT_CAL_NEW_PPM) told.new_ppm = v >> 8;
            if (b[0] == CMD_SERVER_REPORT && b[1] == SERVER_REPORT_CAL_SIGNAL) { told.db = v >> 8 & 255; told.reason = v >> 16; }
            if (b[0] == CMD_GET_SET_CAL_FREQ_DELTA) { told.delta = v; return told.status; }
        }
    return -1;
}
static int run_check(int c, int answer)
{ core_cal_answer = answer; listen_for(c, 60); put(c, CMD_SET_FREQ_CAL_CHECK, 1); return hear_result(c); }
static int run_auto(int c)              /* as older clients start it */
{
    core_cal_answer = 1; listen_for(c, 60);
    put(c, CMD_SET_CAL_LOOSE, 1); put(c, CMD_SET_FREQ_CAL_CHECK, 0); put(c, CMD_SET_CAL_MODE, 0); put4(c, CMD_START_CALIBRATE, 20000000);
    return hear_result(c);
}
/* ---- TUN from CW: recv hears of TUNE mode (and goes silent) before the radio's receive frequency moves ---- */
extern void (*fake_on_lo)(void);
extern int parse_record(char *record, int size);
static volatile int lo_moves, recv_mode_then;
static void lo_moved(void) { recv_mode_then = core_mode[0]; lo_moves++; }
static void tune_order(int c)
{
    int by_cat, i; long cw;
    send_frequencies();
    connect_client(c);
    for (by_cat = 0; by_cat < 2; by_cat++) {
        const char *n = by_cat ? "TUN by CAT" : "TUN button"; char rec[40] = "AC111;";
        put(c, CMD_SET_MAIN_MODE, MODE_CW); put4(c, CMD_SET_MAIN_FREQ, 14050000);
        WAIT(core_mode[0] == MODE_CW && fake_lo == 14050000 + SSB_OFFSET + G_CW_Offset, 1500); ms(100); cw = fake_lo;
        lo_moves = 0; recv_mode_then = -1; fake_on_lo = lo_moved;
        if (by_cat) parse_record(rec, 6);
        else { put(c, CMD_SET_MAIN_MODE, MODE_TUNE); put(c, CMD_SET_RIG_TUNE, 1); }
        CHECK(WAIT(lo_moves, 1500) && recv_mode_then == MODE_TUNE, "%s in CW: recv is in TUNE mode before the receive frequency moves (mode then: %d)", n, recv_mode_then);
        WAIT(fake_ptt == 1, 1000); i = core_tx[0];          /* recv is told of transmit just after the radio is keyed */
        CHECK(WAIT(fake_ptt == 1 && core_mode[0] == MODE_TUNE && core_mode[1] == MODE_TUNE && core_tx[0] == 1, 500),
              "  transmit on, recv and trans in TUNE mode (ptt %d, modes %d %d, recv transmit %d, at keying %d)", fake_ptt, core_mode[0], core_mode[1], core_tx[0], i);
        CHECK(fake_lo == cw - G_CW_Offset, "  tune carrier is on the dial: the CW pitch is taken out (%ld Hz)", fake_lo - cw);
        fake_on_lo = NULL;
        if (by_cat) { ms(2100); strcpy(rec, "AC111;"); parse_record(rec, 6); }
        else { put(c, CMD_SET_MAIN_MODE, MODE_CW); put(c, CMD_SET_RIG_TUNE, 0); }
        CHECK(WAIT(all_rx() && core_mode[0] == MODE_CW && core_mode[1] == MODE_CW && fake_lo == cw, 2000), "  off: receive, CW and its frequency are back (ptt %d, mode %d)", fake_ptt, core_mode[0]);
    }
    leave(c); force_rx();
}
static void correction(int c)
{
    int v, i; long lo;
    put_file("freq_cal.ini", "PPM_INT=0,PPM_DEC=-46,DELTA=0;\nCALIBRATION_TEMPERATURE=40;\n");   /* another radio's file */
    fake_radio_ppm(-160);
    send_frequencies();
    operate(c, 20000000, MODE_AM);

    G_firmware_type = FIRMWARE_TYPE_PSOC;
    ms(100);
    /* CHECK: nothing changes in the radio; the client is told everything */
    core_xtal = -95; i = fake_ppm_sets; v = core_cal_reqs;
    CHECK(run_check(c, 1) == 1 && fake_ppm_sets == i && RADIO_PPM == -160, "CHECK changes nothing in the radio (%d, %d)", told.status, RADIO_PPM);
    CHECK(core_cal_reqs == v + 1 && core_cal_req < 0 && (core_cal_req >> 12 & 4095) == 800 && (core_cal_req & 4095) == -G_CW_Offset, "recv is asked once, with the CW pitch in use (0x%X)", core_cal_req);
    CHECK(told.new_ppm == -95 && told.ppm == -160 && told.delta == 12 && told.error == 1201 && told.db == 45 && told.reason == 0,
          "the client is told: new %d, in use %d, %d Hz, %d, %d dB, %d", told.new_ppm, told.ppm, told.delta, told.error, told.db, told.reason);
    CHECK(G_tune_freq == 20000000 && G_mode == 'A', "back to 20 MHz AM (%u %c)", G_tune_freq, G_mode);
    listen_for(c, 60); put(c, CMD_SET_CALIBRATION_FINISHED, CALIBRATION_STORE_CHECK);
    CHECK(hear_result(c) == 1 && RADIO_PPM == -95 && told.ppm == -95 && told.delta == 12, "stored when the client says so (%d, %d)", told.status, RADIO_PPM);
    i = fake_ppm_sets; listen_for(c, 60); put(c, CMD_SET_CALIBRATION_FINISHED, CALIBRATION_STORE_CHECK);
    CHECK(hear_result(c) == 2 && fake_ppm_sets == i, "stored once only (%d)", told.status);
    CHECK(run_check(c, 1) == 1 && abs(told.error) < 100 && abs(told.new_ppm + 95) <= 1, "CHECK afterwards: %d x 0.01 Hz, %d", told.error, told.new_ppm);
    put(c, CMD_SET_FORCE_CALIBRATION, 1); put(c, CMD_SET_CALIBRATION_FINISHED, 0); ms(100);
    listen_for(c, 60); put(c, CMD_SET_CALIBRATION_FINISHED, CALIBRATION_STORE_CHECK);
    CHECK(hear_result(c) == 2 && fake_ppm_sets == i, "MANUAL in between: the old CHECK is not stored");

    /* AUTO, as older clients do it */
    core_xtal = -135; fake_ppm_late = 1;                    /* the fault seen on 2026-12-29 */
    CHECK(run_auto(c) == 1 && RADIO_PPM == -135 && fake_ppm_late == 0 && told.delta == -9, "AUTO; value taken too early by the radio: sent again (%d, %d, %d)", told.status, RADIO_PPM, told.delta);
    core_xtal = 3000; CHECK(run_auto(c) == 1 && RADIO_PPM == 3000, "over 600 Hz off in one run (%d, %d Hz)", RADIO_PPM, told.delta);
    fake_ppm_late = -1; i = fake_ppm_sets; core_xtal = -130;
    CHECK(run_auto(c) == CALIBRATION_NOT_STORED && fake_ppm_sets - i == 5, "radio never takes it: the client is told (%d, %d tries)", told.status, fake_ppm_sets - i);
    CHECK(G_int * 100 + G_dec == RADIO_PPM, "start point = what the radio has");
    fake_ppm_late = 0; fake_radio_ppm(-130); i = fake_ppm_sets;

    /* Ron's test of 2026-12-30: on the FREQ CAL tab the radio is in CW all the time */
    put(c, CMD_SET_MAIN_MODE, MODE_CW); put4(c, CMD_SET_MAIN_FREQ, 5000000); ms(100); core_xtal = -96;
    put(c, CMD_SET_FORCE_CALIBRATION, 1); put(c, CMD_SET_CAL_SET_FINE, 134); put(c, CMD_SET_FORCE_CALIBRATION, 0); put(c, CMD_SET_CALIBRATION_FINISHED, 1);
    CHECK(WAIT(RADIO_PPM == 4, 1000), "CW: MANUAL puts it 1 ppm off (%d)", RADIO_PPM); ms(150);
    CHECK(labs(fake_real_lo - fake_lo) <= 1, "CW: a new correction does not leave the radio 100 Hz off (%ld Hz)", fake_real_lo - fake_lo);
    CHECK(run_check(c, 1) == 1 && abs(told.new_ppm + 96) <= 1, "CW: the measurement asks for -0.96 (%d, %d Hz)", told.new_ppm, told.delta);
    listen_for(c, 60); put(c, CMD_SET_CALIBRATION_FINISHED, CALIBRATION_STORE_CHECK); hear_result(c);
    CHECK(run_check(c, 1) == 1 && abs(told.new_ppm + 96) <= 1 && abs(told.error) < 100, "CW: CHECK right after storing sees the new correction (%d x 0.01 Hz)", told.error);
    v = fake_ppm_sets; put(c, CMD_SET_CAL_RESET, 1); WAIT(fake_ppm_sets > v, 1000); ms(150);
    CHECK(labs(fake_real_lo - fake_lo) < 200 && fake_real_lo == fake_lo - (long)(fake_lo / 1e6 * RADIO_PPM / 100), "CW: RESET too (%ld Hz, %d)", fake_real_lo - fake_lo, RADIO_PPM);
    put4(c, CMD_SET_MAIN_FREQ, 20000000); put(c, CMD_SET_MAIN_MODE, MODE_AM); ms(100);
    fake_radio_ppm(-130); core_xtal = -130; i = fake_ppm_sets;

    /* no good signal, no answer, a wrong station */
    CHECK(run_check(c, 2) == 0 && told.reason == CAL_REASON_WEAK && told.delta == 10000, "too weak (%d, reason %d)", told.status, told.reason);
    CHECK(run_check(c, 3) == 0 && told.reason == CAL_REASON_UNSTEADY, "not steady (%d, reason %d)", told.status, told.reason);
    CHECK(run_check(c, 4) == 0 && told.reason == CAL_REASON_NO_ANSWER, "older recv: failed, said at once (%d, reason %d)", told.status, told.reason);
    v = G_cal_time_limit; G_cal_time_limit = 200;
    CHECK(run_check(c, 0) == 0 && told.reason == CAL_REASON_NO_ANSWER && G_mode == 'A', "no answer: failed after the time limit (%d, reason %d)", told.status, told.reason);
    G_cal_time_limit = v;
    core_cal_extra = -1500;
    CHECK(run_check(c, 1) == 1 && told.reason == CAL_REASON_TOO_FAR && told.new_ppm == 99999 && abs(told.delta - 1500) <= 1, "75 ppm off is not believed (reason %d, %d Hz)", told.reason, told.delta);
    CHECK(run_auto(c) == 0 && told.reason == CAL_REASON_TOO_FAR, "nor stored by AUTO (%d)", told.status);
    core_cal_extra = 0;
    core_cal_answer = 1; listen_for(c, 60); put(c, CMD_SET_FREQ_CAL_CHECK, 1); put(c, CMD_SET_CAL_ABORT, 1); v = 0;
    said(c, CMD_SET_CAL_ABORT, &v, 1000); ms(150);
    listen_for(c, 100);
    CHECK(v == 1 && !seen[CMD_SET_CALIBRATION_FINISHED] && G_mode == 'A', "stopped at once; the late answer is dropped (%d)", v);
    CHECK(run_check(c, 1) == 1, "and the next run works at once (%d)", told.status);
    core_cal_answer = 1; listen_for(c, 60); put(c, CMD_SET_FREQ_CAL_CHECK, 1); ms(20); put4(c, CMD_SET_MAIN_FREQ, 20000500);
    CHECK(hear_result(c) == 0 && told.reason == CAL_REASON_UNSTEADY && G_tune_freq == 20000500, "tuned away meanwhile: no result, tuning stays (%d, %u)", told.reason, G_tune_freq);
    CHECK(fake_ppm_sets == i && RADIO_PPM == -130, "none of these changed the radio");

    /* Geminus: whole Hz are big steps down there */
    put4(c, CMD_SET_MAIN_FREQ, 880000); ms(100); core_xtal = -330;
    CHECK(run_check(c, 1) == 1 && (core_cal_req >> 12 & 4095) == 55 && abs(told.new_ppm + 330) <= 1, "880 kHz: %d for -330", told.new_ppm);
    listen_for(c, 60); put(c, CMD_SET_CALIBRATION_FINISHED, CALIBRATION_STORE_CHECK); hear_result(c); v = RADIO_PPM;
    CHECK(run_check(c, 1) == 1 && abs(v + 330) <= 1 && abs(told.new_ppm + 330) <= 1 && abs(told.error) < 100, "the next CHECK asks for the same (%d, %d x 0.01 Hz)", told.new_ppm, told.error);
    put4(c, CMD_SET_MAIN_FREQ, 198000); ms(100);
    CHECK(run_check(c, 1) == 1 && abs(told.new_ppm + 330) <= 1, "198 kHz gives the same (%d)", told.new_ppm);
    put4(c, CMD_SET_MAIN_FREQ, 20000000); core_cal_answer = 0; ms(100);
    fake_radio_ppm(-130);

    /* RIT */
    ms(60); lo = fake_lo;
    G_Rit_Offset = 300; G_Rit_Status = 1; freq_queue_add(G_tune_freq);
    CHECK(WAIT(fake_lo == lo + 300, 1000), "RIT moves the receiver (%ld)", fake_lo - lo);
    put4(c, CMD_START_CALIBRATE, 20000000); ms(150);
    CHECK(fake_lo < lo + 100, "RIT is left out during a calibration (%ld)", fake_lo - lo);
    put(c, CMD_SET_CAL_ABORT, 1); ms(150);
    CHECK(WAIT(fake_lo == lo + 300, 1000), "RIT is back afterwards (%ld)", fake_lo - lo);
    G_Rit_Status = 0; G_Rit_Offset = 0; freq_queue_add(G_tune_freq); WAIT(fake_lo == lo, 1000);

    /* MANUAL */
    i = fake_ppm_sets; listen_for(c, 60);
    put(c, CMD_SET_FORCE_CALIBRATION, 1); v = 9999; said(c, CMD_SET_CAL_SET_FINE, &v, 1000);
    CHECK(v == -130, "MANUAL: the client is told the correction in use (%d)", v);
    put(c, CMD_SET_CAL_SET_FINE, 25); said(c, CMD_SET_CAL_SET_FINE, &v, 1000);
    CHECK(v == -105 && WAIT(fake_lo == lo - 5, 1000), "0.25 ppm = 5 Hz at 20 MHz (%d, %ld)", v, fake_lo - lo);
    put(c, CMD_SET_CAL_SET_FINE, -25);
    CHECK(WAIT(fake_lo == lo + 5, 1000), "minus works too (%ld)", fake_lo - lo);
    put(c, CMD_SET_CAL_SET_COARSE, 1);
    CHECK(WAIT(fake_lo == lo - 20, 1000), "whole ppm from an older client (%ld)", fake_lo - lo);
    CHECK(fake_ppm_sets == i && RADIO_PPM == -130, "nothing is stored while stepping");
    put(c, CMD_SET_FORCE_CALIBRATION, 0); put(c, CMD_SET_CALIBRATION_FINISHED, 0);
    CHECK(WAIT(fake_lo == lo, 1000) && fake_ppm_sets == i, "not accepted: as before (%ld)", fake_lo - lo);
    put(c, CMD_SET_FORCE_CALIBRATION, 1); put(c, CMD_SET_FORCE_CALIBRATION, 0); put(c, CMD_SET_CALIBRATION_FINISHED, 1); ms(100);
    CHECK(fake_ppm_sets == i && RADIO_PPM == -130, "accepted without a step: the decimals stay (%d)", RADIO_PPM);
    put(c, CMD_SET_FORCE_CALIBRATION, 1); put(c, CMD_SET_CAL_SET_FINE, -40); put(c, CMD_SET_FORCE_CALIBRATION, 0);
    put(c, CMD_SET_CALIBRATION_FINISHED, 1);
    CHECK(WAIT(RADIO_PPM == -170, 1000) && WAIT(fake_lo == lo, 1000), "accepted: stored, shift gone (%d, %ld)", RADIO_PPM, fake_lo - lo);
    i = fake_ppm_sets;
    put(c, CMD_SET_FORCE_CALIBRATION, 1); put(c, CMD_SET_CAL_SET_FINE, 500);
    CHECK(WAIT(fake_lo == lo - 100, 1000), "MANUAL again (%ld)", fake_lo - lo);
    leave(c);
    CHECK(WAIT(fake_lo == lo, 1000) && fake_ppm_sets == i, "client gone during MANUAL: radio as before (%ld)", fake_lo - lo);
    force_rx();
}

/* ---- the WWV time goes from recv to the client as it is ---- */
static void wwv_time(int c)
{
    static const int times[] = { 0, 1, 1798521731 };
    unsigned char b[4096]; int rx = udp("127.0.0.1", 0), i, n, v, tries;
    connect_client(c);
    for (i = 0; i < 3; i++) {
        put4(rx, CMD_SET_WWV_TIME, times[i]);
        for (tries = 0, v = -1; tries < 200; tries++) {
            n = recv(c, b, sizeof b, 0);
            if (n == 5 && b[0] == CMD_SET_WWV_TIME) { memcpy(&v, b + 1, 4); break; }
        }
        CHECK(v == times[i], "WWV time from recv reaches the client (%d)", v);
    }
    leave(c); close(rx);
}

/* ---- H3: USB to the radio fails ---- */
static void radio_lost(int c)
{
    char text[4200]; int i;
    send_frequencies();
    operate(c, 10000000, MODE_AM);
    CHECK(WAIT(core_freq == 10000000, 1000), "recv is told the receive frequency (%d)", core_freq);
    ms(100); i = core_freqs; put4(c, CMD_SET_MAIN_FREQ, 10000000); ms(100);
    CHECK(core_freqs == i, "same frequency again: not sent again (%d)", core_freqs - i);
    put4(c, CMD_SET_MAIN_FREQ, 10000100);
    CHECK(WAIT(core_freq == 10000100 && core_freqs == i + 1, 1000), "a 100 Hz step: sent once (%d)", core_freq);
    core_freq = 0; i = core_repeats;
    CHECK(WAIT(core_freq == 10000100 && core_repeats > i, 2000), "a recv started later gets it with the keep-alive");
    for (i = 0; i < 2; i++) {
        operate(c, 7123000, MODE_LSB); ms(50);
        while (message_queue_dequeue(text)) ;
        put(c, i ? CMD_SET_RIG_TUNE : CMD_SET_TX_ON, 1); WAIT(fake_ptt == 1, 1000);
        fake_radio_off = 1; fake_usb_down = 1; fake_reopens = 0;
        put(c, i ? CMD_SET_RIG_TUNE : CMD_SET_TX_ON, 0);
        CHECK(WAIT(Radio_lost() && fake_reopens > 0, 2000), "%s off fails: USB is opened again", i ? "TUN" : "PTT");
        CHECK(!G_PTT && !G_Tune && core_tx[0] == 0 && core_tx[1] == 0, "ms-sdr and both cores in receive meanwhile");
        CHECK(message_queue_dequeue(text) && !strncmp(text, "RADIO NOT ANSWERING", 19), "the client is told");
        put(c, CMD_SET_TX_ON, 1); ms(60);
        CHECK(!G_PTT && core_tx[1] == 0, "transmit is refused meanwhile");
        put(c, CMD_SET_TX_ON, 0); ms(30);
        put4(c, CMD_SET_MAIN_FREQ, 3777000); put(c, CMD_SET_MAIN_MODE, MODE_AM); ms(60);
        memset((void *)fake_sent, 0, sizeof fake_sent);
        fake_radio_off = 0;
        CHECK(WAIT(!Radio_lost() && fake_ptt == 0, 1000), "radio back: PTT off reaches it");
        CHECK(WAIT(fake_sent[CMD_SET_FREQ] && fake_sent[CMD_SET_RADIO_TX_FREQ] && fake_sent[SET_CW_MODE] &&
                   fake_sent[CMD_SET_TRANSCEIVER_CW_PITCH] && fake_sent[CMD_SET_PA_BYPASS] && fake_sent[SET_TX_HOLD], 1000),
              "and its settings (frequency, mode, pitch, AMP, keyer)");
        CHECK(G_mode == 'A' && G_tune_freq == 3777000, "tuning and mode changed meanwhile are kept");
        put(c, CMD_SET_TX_ON, 1);
        CHECK(WAIT(fake_ptt == 1, 1000), "transmit works again");
        put(c, CMD_SET_TX_ON, 0); WAIT(all_rx(), 1000);
    }
    fake_usb_down = 1; put4(c, CMD_SET_MAIN_FREQ, 7124000);
    CHECK(WAIT(!fake_usb_down && !Radio_lost(), 2000), "a failed tuning step recovers too"); ms(100);

    fake_reopens = 0; fake_refuse = CMD_SET_PA_BYPASS; put(c, CMD_SET_PA_BYPASS, 1); ms(100);
    CHECK(!Radio_lost() && !fake_reopens && !stopped, "a command the radio refuses changes nothing else");
    fake_refuse = -1;

    fake_radio_off = 1; fake_usb_down = 1; put4(c, CMD_SET_MAIN_FREQ, 7125000);
    CHECK(WAIT(stopped == 100 + STOP_PROFICIO_COMMS, 4000), "radio gone for good: ms-sdr stops, as before (%d)", stopped);
    leave(c);
}

/* ---- H2: reconnecting ---- */
static void reconnect(int c)
{
    int c2;
    alive = 1;
    put(c, CMD_CHECK_GUI_STATUS, 1); listen_for(c, 800);
    CHECK(seen[CMD_SET_DISPLAY_FREQ] && seen[CMD_SET_BAND], "connect: frequency and band sent");
    put(c, CMD_CHECK_GUI_STATUS, 1); listen_for(c, 800);
    CHECK(seen[CMD_SET_DISPLAY_FREQ] && seen[CMD_SET_BAND] && seen[CMD_GET_SET_MSSDR_STATUS],
          "same client restarted while its session is held: full state sent again");
    put(c, CMD_CHECK_GUI_STATUS, 0x0101); listen_for(c, 300);
    CHECK(seen[CMD_GET_SET_MSSDR_STATUS] && !seen[CMD_SET_DISPLAY_FREQ],
          "\"are you there\" (0xFE 01 01) with the session still held: short answer only");
    alive = 0;
    CHECK(WAIT(!G_client_session_active, 5000), "silent client: session released");
    alive = 1;
    put(c, CMD_CHECK_GUI_STATUS, 0x0101); listen_for(c, 800);
    CHECK(G_client_session_active && seen[CMD_SET_DISPLAY_FREQ], "\"are you there\" after a drop: session and full state back");
    c2 = udp("127.0.0.1", 0);
    put(c2, CMD_CHECK_GUI_STATUS, 1); listen_for(c2, 200);
    CHECK(seen[CMD_SET_EXTENDED_COMMAND] && !seen[CMD_GET_SET_MSSDR_STATUS], "second client still refused, and told so");
    listen_for(c, 100);
    put(c2, CMD_CHECK_GUI_STATUS, 0x0101); listen_for(c, 200);
    CHECK(!seen[CMD_SET_EXTENDED_COMMAND], "a refused client that keeps asking does not disturb the client in use");
    leave(c);
    put(c2, CMD_CHECK_GUI_STATUS, 0x0101); listen_for(c2, 800);
    CHECK(seen[CMD_SET_DISPLAY_FREQ], "and gets the radio once it is free");
    put(c2, CMD_CHECK_GUI_STATUS, 0); WAIT(!G_client_session_active, 2000);
    close(c2);
    leave(c);
}

/* ---- H1: who may operate the radio ---- */
static void who_may_operate(int c)
{
    int far1, far2;
    if (!lan_ip[0]) { printf("  skip  no network address on this machine\n"); return; }
    far1 = udp(lan_ip, 0); far2 = udp(lan_ip, 0);
    connect_client(c);
    put_to(far1, lan_ip, CMD_SET_TX_ON, 1); ms(150);
    CHECK(fake_ptt == 0, "another machine cannot key the radio during a session");
    put_to(far1, lan_ip, CMD_SET_RIG_TUNE, 1); ms(150);
    CHECK(fake_ptt == 0, "another machine cannot start TUN");
    force_rx();
    leave(c);
    put_to(far1, lan_ip, CMD_SET_TX_ON, 1); ms(150);
    CHECK(fake_ptt == 0, "another machine cannot key the radio with no session");
    force_rx();
    put_to(far1, lan_ip, CMD_CHECK_GUI_STATUS, 1);
    CHECK(WAIT(G_client_session_active, 2000), "a remote client can connect");
    ms(200);
    put_to(far1, lan_ip, CMD_SET_TX_ON, 1);
    CHECK(WAIT(fake_ptt == 1, 1000), "the connected remote client can key");
    put_to(far1, lan_ip, CMD_SET_TX_ON, 0); WAIT(fake_ptt == 0, 1000);
    put_to(far2, lan_ip, CMD_SET_TX_ON, 1);
    CHECK(WAIT(fake_ptt == 1, 1000), "a helper program on the client's PC still works");
    put_to(far2, lan_ip, CMD_SET_TX_ON, 0); WAIT(fake_ptt == 0, 1000);
    put(c, CMD_SET_TX_ON, 1);
    CHECK(WAIT(fake_ptt == 1, 1000), "programs on the radio's own machine still work");
    put(c, CMD_SET_TX_ON, 0); WAIT(fake_ptt == 0, 1000);
    put_to(far1, lan_ip, CMD_CHECK_GUI_STATUS, 0); WAIT(!G_client_session_active, 1000);
    close(far1); close(far2); force_rx();
}

/* ---- M8 / M9: settings files ---- */
extern int Update_PPM_ini();
extern char G_Client_Host_Name[80];
static char dir[256];
static size_t __attribute__((noipa)) len_of(const char *s) { return strlen(s); }
static ino_t inode(const char *name)
{ char p[400]; struct stat st; snprintf(p, sizeof p, "%s/%s", dir, name); return stat(p, &st) ? 0 : st.st_ino; }
static void put_file(const char *name, const char *text)
{ char p[400]; FILE *f; snprintf(p, sizeof p, "%s/%s", dir, name); f = fopen(p, "w"); fputs(text, f); fclose(f); }
static int file_has(const char *name, const char *text)
{ char p[400], b[8192]; FILE *f; size_t n; snprintf(p, sizeof p, "%s/%s", dir, name);
  if (!(f = fopen(p, "r"))) return 0; n = fread(b, 1, sizeof b - 1, f); b[n] = 0; fclose(f); return strstr(b, text) != NULL; }
/* A program holding the old file open must still see all of it: true only if the save
 * went to a new file that then took the name. */
#define SAVED_SAFELY(name, call) ({ char p_[400]; char b_[64] = {0}; FILE *f_; put_file(name, "OLD CONTENT\n"); \
    snprintf(p_, sizeof p_, "%s/%s", dir, name); f_ = fopen(p_, "r"); call; \
    if (!fgets(b_, sizeof b_, f_)) b_[0] = 0; fclose(f_); !strcmp(b_, "OLD CONTENT\n"); })
static void files(void)
{
    char tmp[400];
    CHECK(SAVED_SAFELY("startup.ini", Update_Startup(7074000, 'U')) && file_has("startup.ini", "FREQUENCY=7074000;"),
          "startup.ini: replaced in one step");
    CHECK(SAVED_SAFELY("user_controls.ini", User_Controls_Update_Init_File()) && file_has("user_controls.ini", "CMD_SET_ALC_MULTIPLIER="),
          "user_controls.ini: replaced in one step");
    CHECK(SAVED_SAFELY("cw.ini", Update_CW_ini()) && file_has("cw.ini", "CW_Side_Tone_Volume="), "cw.ini: replaced in one step");
    CHECK(SAVED_SAFELY("freq_cal.ini", Update_PPM_ini(3, 4, 5)) && file_has("freq_cal.ini", "PPM_INT=3,PPM_DEC=4"),
          "freq_cal.ini: replaced in one step");
    snprintf(tmp, sizeof tmp, "ls %s/*.tmp 2>/dev/null | grep -q .", dir);
    CHECK(system(tmp) != 0, "no temporary files left behind");
}
static void broken_mscc_ini(void)
{
    char rec[132];
    G_Client_Host_Name[0] = 0;
    strcpy(rec, "MSCC_IP=192.168.1.20\n"); Parse_mscc_record(rec);
    CHECK(!strcmp(G_Client_Host_Name, "192.168.1.20"), "MSCC_IP without ';' is read (got \"%s\")", G_Client_Host_Name);
    strcpy(rec, "MSCC_IP=192.168.1.21;\n"); Parse_mscc_record(rec);
    CHECK(!strcmp(G_Client_Host_Name, "192.168.1.21"), "a second MSCC_IP line replaces the first (got \"%s\")", G_Client_Host_Name);
    memset(rec, 'x', sizeof rec); memcpy(rec, "MSCC_IP=", 8); strcpy(rec + 120, ";\n");
    Parse_mscc_record(rec);
    CHECK(len_of(G_Client_Host_Name) < 80, "an over-long MSCC_IP does not overrun (length %zu)", len_of(G_Client_Host_Name));
}

/* ---- amplifier calibration kept in the radio (Black Pill 3.24+, all PSoC radios since 12-26) ---- */
extern volatile int fake_qro, fake_qro_mask, fake_qro_value[12], fake_qro_asked;
extern int Radio_has_qro_store(void), Amplifier_cal_value(int), Init_amplifier_calibration();
extern void Radio_cal_load_qro(void), Radio_cal_store_qro(int, int);
static int accepts(int type, int major, int minor)
{ G_firmware_type = type; G_major_version = major; G_minor_version = minor; return Radio_has_qro_store(); }
static void amplifier_in_radio(void)
{
    int type = G_firmware_type, major = G_major_version, minor = G_minor_version, i;
    static const int psoc[][2] = { {1,200},{6,200},{3,200},{8,200},{4,200},{7,200},{5,1},{2,1},{1,249},{1,250} };
    for (i = 0; i < 10; i++) {
        fake_qro = 1; fake_qro_mask = 0; accepts(FIRMWARE_TYPE_PSOC, psoc[i][0], psoc[i][1]); Radio_cal_load_qro();
        CHECK(Radio_has_qro_store(), "PSoC %d.%d answers: store used", psoc[i][0], psoc[i][1]);
        G_Radio_Cal_Save_Pending = 1; Radio_cal_save_tick();       /* empty the queue */
        fake_qro = 0; Radio_cal_load_qro();
        CHECK(!Radio_has_qro_store(), "PSoC %d.%d refuses: file only", psoc[i][0], psoc[i][1]);
    }
    CHECK(accepts(FIRMWARE_TYPE_STM32, 3, 24) && accepts(FIRMWARE_TYPE_STM32, 1, 31) && !accepts(FIRMWARE_TYPE_STM32, 3, 23),
          "Black Pill as before: from 24");
    put_file("amplifier_cal.ini", "RECORD=4,BAND=4,POWER_LEVEL=-22;\nRECORD=5,BAND=5,POWER_LEVEL=-37;\nRECORD=6,BAND=6,POWER_LEVEL=-99;\n");
    accepts(FIRMWARE_TYPE_PSOC, 1, 246); Init_amplifier_calibration();
    Radio_cal_load_qro();
    CHECK(Amplifier_cal_value(4) == -22, "1.246 has no store: file used");
    fake_qro_asked = 0; Radio_cal_store_qro(4, -30); G_Radio_Cal_Save_Pending = 1; Radio_cal_save_tick();
    CHECK(fake_qro_asked == 0, "1.246: nothing sent to the radio");
    fake_qro = 1; fake_qro_mask = 1 << 5; fake_qro_value[5] = -40;         /* radio band 5 = record 4 = 30 m */
    accepts(FIRMWARE_TYPE_PSOC, 1, 200); Radio_cal_load_qro();
    CHECK(Amplifier_cal_value(4) == -40, "1.200: the radio's 30 m value wins (%d)", Amplifier_cal_value(4));
    G_Radio_Cal_Save_Pending = 1; Radio_cal_save_tick();
    CHECK(fake_qro_value[4] == -37 && (fake_qro_mask & 1 << 4), "20 m from the file is copied into the radio (%d)", fake_qro_value[4]);
    CHECK(!(fake_qro_mask & 1 << 3), "17 m, not calibrated, is not copied");
    for (i = 0; i < 12; i++) Radio_cal_store_qro(i, -99);
    G_Radio_Cal_Save_Pending = 1; Radio_cal_save_tick();
    CHECK(fake_qro_mask == 0xfff && fake_qro_value[5] == -99 && fake_qro_value[11] == -99, "reset: -99 on all bands in the radio");
    fake_qro = 0; G_firmware_type = type; G_major_version = major; G_minor_version = minor;
}

int main(int argc, char **argv)
{
    char home[] = "/tmp/mscc-test-home-XXXXXX", cmd[400];
    pthread_t t; int c, rc;
    only_group = argc > 1 ? argv[1] : NULL;
    setenv("HOME", mkdtemp(home), 1);
    snprintf(dir, sizeof dir, "%s/.local/mscc", home);
    snprintf(cmd, sizeof cmd, "mkdir -p %s", dir); system(cmd);
    put_file("startup.ini", "FREQUENCY=14074000;\nMODE=U;\n");
    snprintf(cmd, sizeof cmd, "/tmp/mscc-test-ms-sdr-%s.log", only_group ? only_group : "all");
    G_fp_logfile = fopen(cmd, "w"); setvbuf(G_fp_logfile, NULL, _IOLBF, 0);
    if (GROUP("files: replaced in one step (M8)")) files();
    if (GROUP("parse: broken mscc.ini (M9)")) broken_mscc_ini();
    strcpy(G_Client_Host_Name, "127.0.0.1");
    G_ms_sdr_port = P_MS; G_sdrcore_recv_port = P_RX; G_sdrcore_trans_port = P_TX; G_gui_port = P_GUI;
    G_transceiver_initialization_status = TRUE;
    G_major_version = 3; G_minor_version = 99;
    G_PTT_Switch_Allow = TRUE;
    G_all_threads_run = TRUE;
    find_lan_ip();
    pthread_create(&t, NULL, core_thread, (void *)0);
    pthread_create(&t, NULL, core_thread, (void *)1);
    c = udp("127.0.0.1", 0);
    pthread_create(&t, NULL, Command_Processor, NULL);
    if (!WAIT(G_network_initialized, 3000)) { printf("command loop did not start\n"); return 2; }
    pthread_create(&t, NULL, Manage_MKII_PTT_Switch, NULL);
    pthread_create(&t, NULL, Flusher_thread, NULL);
    pthread_create(&t, NULL, alive_thread, (void *)(long)c);
    ms(50);
    if (GROUP("lost: client goes away while transmitting (C1)")) { lost_client(c); other_keys_kept(c); }
    if (GROUP("tune: TUN off (H5)")) tune_off(c);
    if (GROUP("tune: TUN in CW, recv is told first")) tune_order(c);
    if (GROUP("limit: transmit time limit")) tx_limit(c);
    if (GROUP("calibration: client lost (H4)")) lost_in_calibration(c);
    if (GROUP("calibration: amplifier values in the radio")) amplifier_in_radio();
    if (GROUP("wwv: the time goes to the client")) wwv_time(c);
    if (GROUP("reconnect: session comes back (H2)")) reconnect(c);
    if (GROUP("access: who may operate (H1)")) who_may_operate(c);
    if (GROUP("calibration: frequency correction reaches the radio")) correction(c);
    if (GROUP("radio: USB fails (H3)")) radio_lost(c);   /* last: ends with the radio gone */
    rc = check_result("ms-sdr");
    snprintf(cmd, sizeof cmd, "rm -rf %s", home); system(cmd);
    fflush(NULL); _exit(rc);
}
