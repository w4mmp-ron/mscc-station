/* The Windows servers' sound devices: renumbered by Windows, unplugged, back again. For sdrcore-recv
 * (-DRECV) and sdrcore-trans, built by check-windows-servers.ps1 from the real sources.
 * The Pa_ functions below replace PortAudio, as on Windows: names are read once at Pa_Initialize, but a
 * device number means whatever Windows has at that place NOW. No sound card is opened. */
#include "extern.h"
#include "check.h"
#include "portaudio.h"

extern PaStreamParameters inputParameters, outputParameters;
extern PaStream *stream;
extern FILE *G_fp_logfile;

struct dev { const char *name; int in, out, plugged, gen, broken; };
static struct dev radio_in = { "Line (Multus Proficio)", 2, 0, 1 }, radio_out = { "Speakers (Multus Proficio)", 0, 2, 1 };
static struct dev head_mic = { "Microphone (USB Advanced Audio ", 1, 0, 1 }, head_spk = { "Speakers (USB Advanced Audio De", 0, 2, 1 };
static struct dev cable_out = { "CABLE-C Output (VB-Audio Cable ", 2, 0, 1 }, cable_in = { "CABLE Input (VB-Audio Virtual C", 0, 2, 1 };
static struct dev web_mic = { "Microphone Array (Webcam)", 2, 0, 1 }, tv = { "Samsung (Display Audio)", 0, 2, 1 };
static struct dev *order[8] = { &head_mic, &radio_in, &cable_out, &web_mic, &tv, &cable_in, &head_spk, &radio_out };

static struct { struct dev *d; PaDeviceInfo info; } list[8];
static int listed, opens, bad;
static struct { int used, on, gi, go; struct dev *in, *out; PaStreamCallback *cb; } st;

static struct dev *now_at(int n)
{ int i; for (i = 0; i < 8; i++) if (order[i]->plugged && n-- == 0) return order[i]; return NULL; }
void mme_list(char *out)
{ int i; struct dev *d; out[0] = 0; for (i = 0; (d = now_at(i)) != NULL; i++) { strcat(out, d->name); strcat(out, "\n"); } }
static void turn(int by)        /* Windows puts the devices in another order */
{ struct dev *o[8]; int i; for (i = 0; i < 8; i++) o[i] = order[(i + by) % 8]; memcpy(order, o, sizeof o); }
static void unplug(struct dev *d) { d->plugged = 0; d->gen++; }

PaError Pa_Initialize(void)
{
    for (listed = 0; (list[listed].d = now_at(listed)) != NULL; listed++) {
        PaDeviceInfo i = { 2, list[listed].d->name, 0, list[listed].d->in, list[listed].d->out, .01, .01, .1, .1, 44100 };
        list[listed].info = i;
        if (listed == 7) { listed = 8; break; }
    }
    return paNoError;
}
PaError Pa_Terminate(void) { if (st.used) bad++; listed = 0; return paNoError; }
int Pa_GetVersion(void) { return 0; }
const PaVersionInfo *Pa_GetVersionInfo(void) { return NULL; }
const char *Pa_GetErrorText(PaError e) { return e ? "fake error" : "OK"; }
const PaHostErrorInfo *Pa_GetLastHostErrorInfo(void) { return NULL; }
PaHostApiIndex Pa_GetHostApiCount(void) { return 1; }
const PaHostApiInfo *Pa_GetHostApiInfo(PaHostApiIndex i) { static PaHostApiInfo a = { 1, paMME, "MME", 8, 0, 4 }; (void)i; return &a; }
PaDeviceIndex Pa_GetDeviceCount(void) { return listed; }
const PaDeviceInfo *Pa_GetDeviceInfo(PaDeviceIndex i) { return i >= 0 && i < listed ? &list[i].info : NULL; }
PaDeviceIndex Pa_GetDefaultOutputDevice(void) { return 0; }
PaDeviceIndex Pa_GetDefaultInputDevice(void) { return 0; }
PaError Pa_IsFormatSupported(const PaStreamParameters *i, const PaStreamParameters *o, double r) { (void)i; (void)o; (void)r; return paFormatIsSupported; }
PaError Pa_OpenStream(PaStream **s, const PaStreamParameters *i, const PaStreamParameters *o, double rate,
                      unsigned long frames, PaStreamFlags f, PaStreamCallback *cb, void *u)
{
    struct dev *in = i ? now_at(i->device) : NULL, *out = o ? now_at(o->device) : NULL;
    (void)rate; (void)frames; (void)f; (void)u;
    opens++;
    if (st.used) bad++;
    if ((i && (!in || !in->in || in->broken)) || (o && (!out || !out->out || out->broken))) return paDeviceUnavailable;
    st.used = 1; st.on = 0; st.in = in; st.out = out; st.cb = cb;
    st.gi = in ? in->gen : 0; st.go = out ? out->gen : 0;
    *s = &st; return paNoError;
}
PaError Pa_StartStream(PaStream *s) { (void)s; st.on = 1; return paNoError; }
PaError Pa_StopStream(PaStream *s) { (void)s; if (!st.used) bad++; st.on = 0; return paNoError; }
PaError Pa_AbortStream(PaStream *s) { return Pa_StopStream(s); }
PaError Pa_CloseStream(PaStream *s) { (void)s; if (!st.used) bad++; st.used = 0; return paNoError; }
static int alive(void) { return st.used && st.on && (!st.in || st.in->gen == st.gi) && (!st.out || st.out->gen == st.go); }
PaError Pa_IsStreamActive(PaStream *s) { (void)s; return st.on; }   /* a dead stream still says "active" */

#ifdef RECV
#define NAME "recv (Windows)"
#define WATCH watch_output
#define OPEN open_output
#define LOCAL st.out
#define PHONES &head_spk
#define DIGITAL &cable_in
#define RADIO_OK (st.in == &radio_in)
#define SAVED(p, d) extern char G_audio_device[], G_digital_audio_device[]; strcpy(G_audio_device, p); strcpy(G_digital_audio_device, d)
#else
#define NAME "trans (Windows)"
extern struct input_devices G_input_devices[];
extern int G_input_device_index;
#define WATCH watch_mic
#define OPEN open_mic
#define LOCAL st.in
#define PHONES &head_mic
#define DIGITAL &cable_out
#define RADIO_OK (st.out == &radio_out)
#define SAVED(p, d) extern char G_operator_audio_device[], G_digital_audio_device[]; strcpy(G_operator_audio_device, p); strcpy(G_digital_audio_device, d)
#endif
extern void WATCH(void);

static void run(int ms)         /* the server's main loop, with sound */
{
    static float in[2 * 4096], out[2 * 4096];
    uint64_t end = GetTickCount64() + ms;
    while (GetTickCount64() < end) {
        if (alive()) st.cb(st.in ? in : NULL, st.out ? out : NULL, 64, NULL, 0, NULL);
        WATCH();
        Sleep(5);
    }
}
static void go(int digital) { manage_stream(0, 0, 2); OPEN(digital); run(50); }
#define ON(d) (alive() && RADIO_OK && LOCAL == (d))

int main(void)
{
    int n;
    struct dev *phones = PHONES, *digital = DIGITAL;
    G_fp_logfile = fopen("NUL", "w");
    mystate.frames = 64; mystate.samplerate = 96000;
    G_mode = 'U';
    SAVED(phones->name, digital->name);

    go(0);              CHECK(ON(phones), "Phones on the saved device");
    n = opens; run(1000); CHECK(opens == n, "nothing is reopened while all is well");
    go(1);              CHECK(ON(digital), "Digital on the saved device");
    turn(3); go(0);     CHECK(ON(phones), "Windows renumbered the devices: Phones still right");
    turn(2); go(1);     CHECK(ON(digital), "renumbered again: Digital still right");
    n = opens; turn(1); run(1000); CHECK(opens == n && ON(digital), "renumbered while running: left alone");

    go(0); unplug(phones); run(600);
    CHECK(ON(NULL), "device unplugged: the radio goes on without it, no other device is used");
    n = opens; run(1000); CHECK(opens == n, "no restarts while it is away");
    go(1);              CHECK(ON(digital), "switch to Digital while Phones is away");
    go(0);              CHECK(ON(NULL), "and back");
    G_tx_mode = TRUE; turn(5); phones->plugged = 1; run(600);
    CHECK(ON(NULL), "plugged in while transmitting: waits");
    G_tx_mode = FALSE; run(600); CHECK(ON(phones), "after that it is used again, by itself");
#ifndef RECV
    { int ch, d = mic_dev(G_input_devices, G_input_device_index, &ch); extern int manage_stream_same_mic(int, int);
      CHECK(manage_stream_same_mic(d, ch), "Phones again with the same mic: known as the same, no restart"); }
#endif
    go(1); unplug(digital); go(1);
    CHECK(ON(NULL), "Digital device away: Phones device is not used for it");
    digital->plugged = 1; run(600); CHECK(ON(digital), "Digital device back");

    phones->broken = 1; go(0); CHECK(ON(NULL), "device does not open: the radio goes on without it");
    phones->broken = 0; run(1500); CHECK(ON(phones), "it is tried again");

    manage_stream(0, 0, 2); n = opens; run(1000); CHECK(!st.used && opens == n, "stopped on purpose: stays stopped");
    go(0); unplug(&radio_in); unplug(&radio_out); run(600); CHECK(!alive(), "radio unplugged: no stream");
    turn(1); radio_in.plugged = radio_out.plugged = 1; run(1500); CHECK(ON(phones), "radio back: running again");
    CHECK(bad == 0, "PortAudio always used in the right order (%d wrong)", bad);
    return check_result(NAME);
}
