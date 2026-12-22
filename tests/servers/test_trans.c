/* sdrcore-trans: settings files, command port and remote mic port. No sound card is opened. */
#include "extern.h"
#include "commands.h"
#include "iq.h"
#include "remote_mic.h"
#include "check.h"
#include <ifaddrs.h>
#include <sys/wait.h>

#define P_TX 29210
#define P_MIC 29101
#define CMD_CLIENT_ADDRESS 0x25     /* ms-sdr -> trans: IPv4 of the connected client, 0 = none */
extern void *UDP_Thread(void *);
extern int G_SDRcore_port, G_all_threads_run;
extern iq_stack G_iq_stack[];
extern amplifier_stack G_amp_calibration_stack[12];
extern int init_IQ_structure(), Init_amplifier_calibration(), update_iq_ini_file(), Update_Proficio_User_Power_ini(), Create_amplifier_calibration_file(int);
extern void Init_Proficio_User_power();
extern power_levels G_power_levels;
static char home[] = "/tmp/mscc-test-trans-XXXXXX", dir[200], lan[40];

static void put_file(const char *name, const char *text)
{ char p[300]; FILE *f; snprintf(p, sizeof p, "%s/%s", dir, name); f = fopen(p, "w"); fputs(text, f); fclose(f); }
static int in_child(void (*read)(void), int (*good)(void))
{ int r = fork(); if (!r) { read(); _exit(good() ? 0 : 3); } waitpid(r, &r, 0); return r; }
#define CRASH(r) (WIFSIGNALED(r) ? " (CRASHED)" : "")
static void rd_iq(void) { init_IQ_structure(); }
static void rd_amp(void) { Init_amplifier_calibration(); }
static void rd_pow(void) { G_power_levels.usb_power = 61; G_power_levels.cw_power = 62; Init_Proficio_User_power(); }
static int iq_ok(void) { return G_iq_stack[0].iq_offset == 11 && G_iq_stack[2].iq_offset == 22; }
static int amp_ok(void) { return G_amp_calibration_stack[0].power_level == 51 && G_amp_calibration_stack[2].power_level == 53; }
static int pow_ok(void) { return G_power_levels.usb_power == 71 && G_power_levels.cw_power == 62 && G_power_levels.tune_power == 73; }
static void parse(void)
{
    int r;
    put_file("iq.ini", "RECORD=0,BAND=0,IQ_OFFSET=11\n\nrubbish\nRECORD=1,BAND=1\nRECORD=99,BAND=1,IQ_OFFSET=5\nRECORD=2,BAND=2,IQ_OFFSET=22,IQ_PHASE=3\n");
    r = in_child(rd_iq, iq_ok); CHECK(r == 0, "iq.ini with broken lines: good lines are kept%s", CRASH(r));
    put_file("amplifier_cal.ini", "RECORD=0,BAND=0,POWER_LEVEL=51\n\nRECORD=1\nRECORD=5000000,BAND=1,POWER_LEVEL=9\nRECORD=-1,BAND=1,POWER_LEVEL=9\nRECORD=2,BAND=2,POWER_LEVEL=53\n");
    r = in_child(rd_amp, amp_ok); CHECK(r == 0, "amplifier_cal.ini with broken lines and bad record numbers: good lines are kept%s", CRASH(r));
    put_file("power.ini", "\nUSB_POWER=71,TUNE_POWER=73;\n");
    r = in_child(rd_pow, pow_ok); CHECK(r == 0, "power.ini with missing fields: the others are read, missing ones unchanged%s", CRASH(r));
}
#define SAVED_SAFELY(name, call) ({ char p_[300], b_[64] = {0}; FILE *f_; put_file(name, "OLD CONTENT\n"); \
    snprintf(p_, sizeof p_, "%s/%s", dir, name); f_ = fopen(p_, "r"); call; \
    if (!fgets(b_, sizeof b_, f_)) b_[0] = 0; fclose(f_); !strcmp(b_, "OLD CONTENT\n"); })
static void saves(void)
{
    char c[300];
    CHECK(SAVED_SAFELY("iq.ini", update_iq_ini_file()), "iq.ini: replaced in one step");
    CHECK(SAVED_SAFELY("power.ini", Update_Proficio_User_Power_ini()), "power.ini: replaced in one step");
    CHECK(SAVED_SAFELY("amplifier_cal.ini", Create_amplifier_calibration_file(TRUE)), "amplifier_cal.ini: replaced in one step");
    snprintf(c, sizeof c, "ls %s/*.tmp 2>/dev/null | grep -q .", dir);
    CHECK(system(c) != 0, "no temporary files left behind");
}

static int sock_from(const char *ip)
{ int s = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a = { 0 }; a.sin_family = AF_INET; a.sin_addr.s_addr = inet_addr(ip); bind(s, (void *)&a, sizeof a); return s; }
static void send_to(int s, const char *ip, int port, const void *b, int n)
{ struct sockaddr_in a = { 0 }; a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = inet_addr(ip); sendto(s, b, n, 0, (void *)&a, sizeof a); }
static void cmd(int op, int value)
{ static int s = -1; unsigned char b[5]; if (s < 0) s = sock_from("127.0.0.1"); b[0] = op; memcpy(b + 1, &value, 4); send_to(s, "127.0.0.1", P_TX, b, 5); usleep(30000); }
/* Send 0.4 s of tone from that address; is it in what would be transmitted? */
static int mic_heard(int s, const char *to)
{
    unsigned char b[16 + 480 * 2] = { 0 }; static float out[960 * 2]; int i, k, rate = 48000; short n = 480; float peak = 0; static unsigned short seq;
    remote_mic_reset_stream();
    for (k = 0; k < 40; k++) {
        memcpy(b, "MSA1", 4);
        memcpy(b + 4, &seq, 2); seq++; memcpy(b + 6, &n, 2); b[8] = 1; b[9] = 0; memcpy(b + 10, &rate, 4);
        for (i = 0; i < 480; i++) { short v = (short)(16000 * sin(2 * M_PI * 1000 * i / 48000.0)); memcpy(b + 16 + i * 2, &v, 2); }
        send_to(s, to, P_MIC, b, sizeof b); usleep(1000);
        if (k > 15) { remote_mic_fill_stereo_96k(out, 960); for (i = 0; i < 1920; i++) if (fabsf(out[i]) > peak) peak = fabsf(out[i]); }
    }
    return peak > 0.1f;
}
static void access_test(void)
{
    int far_, near_ = sock_from("127.0.0.1"); unsigned char b[5] = { CMD_SET_COMPRESSION_STATE, 1 };
    if (!lan[0]) { printf("  skip  no network address on this machine\n"); return; }
    far_ = sock_from(lan);
    cmd(CMD_SET_COMPRESSION_STATE, 0);
    send_to(far_, lan, P_TX, b, 5); usleep(50000);
    CHECK(!micstate.enabled, "commands from the network are not accepted, only from this machine");
    cmd(CMD_SET_COMPRESSION_STATE, 1);
    CHECK(micstate.enabled, "commands from this machine work");
    CHECK(mic_heard(far_, lan), "older ms-sdr that does not name the client: remote mic works as before");
    cmd(CMD_CLIENT_ADDRESS, (int)inet_addr("192.0.2.7"));
    CHECK(!mic_heard(far_, lan), "remote mic from another machine than the client is ignored");
    CHECK(mic_heard(near_, "127.0.0.1"), "remote mic from this machine works");
    cmd(CMD_CLIENT_ADDRESS, (int)inet_addr(lan));
    CHECK(mic_heard(far_, lan), "remote mic from the connected client works");
    cmd(CMD_CLIENT_ADDRESS, 0);
    CHECK(!mic_heard(far_, lan), "client gone: remote mic from the network is ignored");
}

int main(int argc, char **argv)
{
    char c[300]; pthread_t t; struct ifaddrs *l, *i; int rc;
    only_group = argc > 1 ? argv[1] : NULL;
    mkdtemp(home); setenv("HOME", home, 1);
    snprintf(dir, sizeof dir, "%s/.local/mscc", home); snprintf(c, sizeof c, "mkdir -p %s", dir); system(c);
    G_fp_logfile = fopen("/tmp/mscc-test-trans.log", "w");
    if (GROUP("parse: broken settings files (M9)")) parse();
    if (GROUP("files: replaced in one step (M8)")) saves();
    getifaddrs(&l);
    for (i = l; i; i = i->ifa_next)
        if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && ((struct sockaddr_in *)i->ifa_addr)->sin_addr.s_addr != htonl(INADDR_LOOPBACK))
            strcpy(lan, inet_ntoa(((struct sockaddr_in *)i->ifa_addr)->sin_addr));
    snprintf(c, sizeof c, "PORT=%d\nPORT=%d;\n", P_MIC, P_MIC); put_file("remote-mic.ini", c);
    if (GROUP("access: who may command the transmitter and feed its mic (H1)")) {
        G_all_threads_run = 1; G_SDRcore_port = P_TX;
        pthread_create(&t, NULL, UDP_Thread, NULL); remote_mic_init(); usleep(1200000);
        CHECK(remote_mic_ready(), "remote mic listener started");
        access_test();
    }
    rc = check_result("trans");
    snprintf(c, sizeof c, "rm -rf %s", home); system(c);
    fflush(NULL); _exit(rc);
}
