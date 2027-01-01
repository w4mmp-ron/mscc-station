/* Windows ms-sdr: asking a WiFi SWR meter that stopped answering may not hold up TUN.
 * The real swr_wifi_meter.c against pretended meters on this PC (127.0.0.1); no server is run. */
#include <winsock2.h>
static unsigned short test_port;
static unsigned short real_htons(unsigned short p) { return (unsigned short)((p << 8) | (p >> 8)); }
#include "extern.h"
#define htons(p) real_htons(test_port)
#include "swr_wifi_meter.c"
#undef htons

/* what the file needs from the rest of ms-sdr */
uint32_t G_tune_freq;
uint8_t G_all_threads_run;
int G_Remote_GUI_Attached;
int G_MSCC_Initialized;
uint8_t G_PTT;
uint8_t G_Tune;
uint32_t line_number;
FILE *G_fp_logfile;
void print_time(int print_new_line) { }
int Gui_send_param(uint8_t op_code, int op_data) { return 0; }
int Gui_send_param_extended(uint8_t op_code, byte *op_data, int size) { return 0; }
int SDRcore_trans_send_param(uint8_t op_code, int op_data) { return 0; }
int Tune_button(int on_off, uint8_t allow_MKII_PTT) { return 0; }
void Set_PTT(int on_off,uint8_t allow_MKII_PTT) { }
void Gui_Add_Message(char * message) { }

static int checks, bad;
static void check(int ok, const char *what, int ms) { checks++; bad += !ok; printf("  %s  %s (%d ms)\n", ok ? "ok  " : "FAIL", what, ms); }

static SOCKET meter(int listening)
{
    struct sockaddr_in a; int n = sizeof(a);
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bind(s, (struct sockaddr *)&a, sizeof(a)); getsockname(s, (struct sockaddr *)&a, &n);
    test_port = ntohs(a.sin_port);
    if (listening) listen(s, 5);
    return s;
}
static DWORD WINAPI answer(LPVOID p)
{
    static const char r[] = "HTTP/1.0 200 OK\r\n\r\n{\"fault\":0,\"tune\":1}";
    char b[512]; SOCKET c = accept(*(SOCKET *)p, NULL, NULL);
    recv(c, b, sizeof(b), 0); Sleep(100); send(c, r, sizeof(r) - 1, 0); closesocket(c);
    return 0;
}
int main(void)
{
    WSADATA w; char resp[512]; int got, ms; ULONGLONG t; SOCKET s;
    WSAStartup(MAKEWORD(2, 2), &w); G_fp_logfile = fopen("NUL", "w");
#define ASK() (t = GetTickCount64(), got = swr_wifi_http_get("127.0.0.1", "/api?tune=1", 300, resp, sizeof(resp)), ms = (int)(GetTickCount64() - t))
    s = meter(1); CreateThread(NULL, 0, answer, &s, 0, NULL); ASK();
    check(got > 0 && strstr(resp, "\"tune\":1") != NULL, "a meter that answers: the answer is read", ms); closesocket(s);
    s = meter(1); ASK();
    check(got <= 0 && ms >= 250 && ms < 700, "a meter that takes the call but never answers: given up in time", ms); closesocket(s);
    s = meter(0); ASK();
    check(got < 0 && ms < 700, "no connection: given up in time", ms); closesocket(s);
    printf("WiFi SWR meter wait: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
