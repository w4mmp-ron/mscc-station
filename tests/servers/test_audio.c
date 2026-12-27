/* H7: audio devices that vanish and return, for sdrcore-recv (-DRECV) and sdrcore-trans.
 * The Pa_ functions below replace PortAudio: cards can be unplugged. No sound card is opened. */
#include "extern.h"
#include "check.h"
#include <portaudio.h>

extern PaStreamParameters inputParameters, outputParameters;
extern void Audio_watchdog(void);
extern int manage_stream(int, int, int);
extern const char *audio_cards_file;
extern PaStream *stream;
extern int G_all_threads_run;
void __wrap_Sleep(unsigned long ms) { (void)ms; }

/* ---- the cards ---- */
struct card { const char *base; int in, out, rate, number, plugged, gen, broken; };
static struct card cards[] = {
    { "Multus IQ: USB Audio", 2, 2, 96000, 1, 1 },
    { "Headset: USB Audio", 2, 2, 48000, 2, 1 },        /* other rate: two streams */
    { "Codec: Analog", 2, 2, 96000, 3, 1 },             /* same rate: one stream */
    { "Webcam: USB Audio", 2, 2, 48000, 2, 0 },         /* a stranger, never chosen */
};
enum { RADIO, HEADSET, CODEC, WEBCAM, CARDS };
static struct { char name[80]; int number; PaDeviceInfo info; } list[CARDS];
static int listed, inits, opens, frozen;
struct st { int used, on, gen[2]; struct card *c[2]; PaStreamCallback *cb; unsigned long frames; int in, out; };
static struct st st[8];

static void write_cards(void)
{
    FILE *f = fopen(audio_cards_file, "w"); int i;
    for (i = 0; i < CARDS; i++) if (cards[i].plugged) fprintf(f, "%d [%s]\n", cards[i].number, cards[i].base);
    fclose(f);
}
static void unplug(int c) { cards[c].plugged = 0; cards[c].gen++; write_cards(); }
static void plug(int c, int number) { cards[c].plugged = 1; cards[c].number = number; write_cards(); }

PaError Pa_Initialize(void)
{
    int i; inits++; listed = 0;
    for (i = CARDS - 1; i >= 0; i--) {
        struct card *c = &cards[i];
        if (!c->plugged) continue;
        snprintf(list[listed].name, 80, "%s (hw:%d,0)", c->base, c->number); list[listed].number = c->number;
        list[listed].info = (PaDeviceInfo){ 2, list[listed].name, 0, c->in, c->out, .01, .01, .1, .1, c->rate }; listed++;
    }
    return paNoError;
}
PaError Pa_Terminate(void) { int i; for (i = 0; i < 8; i++) if (st[i].used) { printf("  open stream at Pa_Terminate\n"); checks_failed++; } listed = 0; return paNoError; }
int Pa_GetVersion(void) { return 0; }
const PaVersionInfo *Pa_GetVersionInfo(void) { return NULL; }
const char *Pa_GetErrorText(PaError e) { return e ? "fake error" : "OK"; }
PaHostApiIndex Pa_GetHostApiCount(void) { return 1; }
const PaHostApiInfo *Pa_GetHostApiInfo(PaHostApiIndex i) { static PaHostApiInfo a = { 1, paALSA, "ALSA", 0, 0, 0 }; return &a; }
PaDeviceIndex Pa_GetDeviceCount(void) { return listed; }
const PaDeviceInfo *Pa_GetDeviceInfo(PaDeviceIndex i) { return i >= 0 && i < listed ? &list[i].info : NULL; }
PaDeviceIndex Pa_GetDefaultOutputDevice(void) { return 0; }
PaDeviceIndex Pa_GetDefaultInputDevice(void) { return 0; }
static struct card *card_at(const PaStreamParameters *p)       /* as ALSA: by card number, whatever is there now */
{
    int i;
    if (p->device >= 0 && p->device < listed)
        for (i = 0; i < CARDS; i++) if (cards[i].plugged && cards[i].number == list[p->device].number) return &cards[i];
    return NULL;
}
PaError Pa_IsFormatSupported(const PaStreamParameters *i, const PaStreamParameters *o, double rate)
{ struct card *c = card_at(i ? i : o); return c && c->rate == (int)rate ? paFormatIsSupported : paInvalidSampleRate; }
PaError Pa_OpenStream(PaStream **s, const PaStreamParameters *i, const PaStreamParameters *o, double rate,
                      unsigned long frames, PaStreamFlags f, PaStreamCallback *cb, void *u)
{
    struct st n = { 1 }; int k;
    opens++; n.cb = cb; n.frames = frames; n.in = i != NULL; n.out = o != NULL;
    if (i) { n.c[0] = card_at(i); if (!n.c[0] || n.c[0]->broken || n.c[0]->rate != (int)rate) return paDeviceUnavailable; n.gen[0] = n.c[0]->gen; }
    if (o) { n.c[1] = card_at(o); if (!n.c[1] || n.c[1]->broken || n.c[1]->rate != (int)rate) return paDeviceUnavailable; n.gen[1] = n.c[1]->gen; }
    for (k = 0; st[k].used; k++) ;
    st[k] = n; *s = &st[k]; return paNoError;
}
PaError Pa_StartStream(PaStream *s) { ((struct st *)s)->on = 1; return paNoError; }
PaError Pa_StopStream(PaStream *s) { ((struct st *)s)->on = 0; return paNoError; }
PaError Pa_AbortStream(PaStream *s) { ((struct st *)s)->on = 0; return paNoError; }
PaError Pa_CloseStream(PaStream *s) { ((struct st *)s)->used = 0; return paNoError; }
PaError Pa_IsStreamActive(PaStream *s)
{
    struct st *x = s; int k;
    for (k = 0; k < 2; k++) if (x->c[k] && x->gen[k] != x->c[k]->gen) return 0;
    return x->on;
}

/* ---- half a second of the server's main loop ---- */
static void run(int halves)
{
    static float out[2 * 8192]; int i, n;
    while (halves--) {
        for (i = n = 0; i < 8; i++) n += st[i].used;
        for (i = 0; i < 8; i++)
            if (st[i].used && !frozen && Pa_IsStreamActive(&st[i]))     /* no samples: the DSP is not under test */
                st[i].cb(NULL, n == 1 ? out : NULL, st[i].frames, NULL, 0, NULL);
        Audio_watchdog();
    }
}
static int in_use(int c)
{
    int i, k;
    for (i = 0; i < 8; i++) for (k = 0; k < 2; k++)
        if (st[i].used && Pa_IsStreamActive(&st[i]) && st[i].c[k] == &cards[c]) return 1;
    return 0;
}
static int index_of(int c)
{ int i; for (i = 0; i < listed; i++) if (strstr(list[i].info.name, cards[c].base)) return i; return -1; }
/* the server's own table entry: must stay right after a new device list */
#ifdef RECV
#define NAME "recv"
#define TABLE G_output_devices
extern struct output_devices G_output_devices[];
extern int num_output_devices_found, G_output_device_index;
#else
#define NAME "trans"
#define TABLE G_input_devices
extern struct input_devices G_input_devices[];
extern int num_input_devices_found, G_input_device_index;
#endif
static void choose(int slot) { manage_stream(0, 0, 2); manage_stream(1, TABLE[slot].device_index, 2); }

static void partner(int c, const char *what)
{
    int n;
    choose(c); run(4);
    CHECK(in_use(RADIO) && in_use(c), "%s: radio and %s run", what, what);
    n = opens; run(200);
    CHECK(opens == n, "%s: nothing is touched while all is well", what);
    unplug(c); run(4);
    CHECK(in_use(RADIO) && !in_use(c), "%s unplugged: the radio audio goes on without it within 2 s", what);
    run(10); n = opens; run(300);
    CHECK(opens == n && in_use(RADIO), "%s stays away: no more interruptions of the radio", what);
    plug(c, cards[c].number); run(16);
    CHECK(in_use(RADIO) && in_use(c), "%s plugged in again: back within 8 s", what);
    unplug(c); run(20); plug(c, 7 + c); run(16);
    CHECK(in_use(RADIO) && in_use(c), "%s back with another card number", what);
    CHECK(TABLE[c].device_index == index_of(c) && TABLE[RADIO].device_index == index_of(RADIO), "%s: device table is right after that", what);
    G_tx_mode = 1; unplug(c); run(20); plug(c, 7 + c); n = opens; run(40);
    CHECK(in_use(RADIO) && !in_use(c) && opens == n, "%s back during transmit: not touched until transmit ends", what);
    G_tx_mode = 0; run(20);
    CHECK(in_use(c), "%s: then it is", what);
}

int main(int argc, char **argv)
{
    char file[80]; int i, n, rc;
    only_group = argc > 1 ? argv[1] : NULL;
    snprintf(file, sizeof file, "/tmp/mscc-test-cards-" NAME "-%d", (int)getpid()); audio_cards_file = file;
    G_fp_logfile = fopen("/tmp/mscc-test-audio-" NAME ".log", "w");
    write_cards(); Pa_Initialize();
    mystate.samplerate = 96000; mystate.frames = 2048; G_all_threads_run = 1;
    for (i = 0; i < CARDS; i++) { TABLE[i].device_index = index_of(i); TABLE[i].num_channels = 2; strcpy(TABLE[i].name, cards[i].base); }
#ifdef RECV
    num_output_devices_found = CARDS; inputParameters.device = index_of(RADIO); inputParameters.channelCount = 2; inputParameters.sampleFormat = paFloat32;
#else
    num_input_devices_found = CARDS; outputParameters.device = index_of(RADIO); outputParameters.channelCount = 2; outputParameters.sampleFormat = paFloat32;
#endif
    printf("audio device lost (H7), " NAME "\n");
    partner(HEADSET, "headset"); partner(CODEC, "codec");

    unplug(RADIO); run(4);
    CHECK(!in_use(RADIO), "radio unplugged");
    run(60); plug(RADIO, 1); run(8);
    CHECK(in_use(RADIO) && in_use(CODEC), "radio back after 30 s: all runs within 4 s");
    unplug(RADIO); run(20); plug(RADIO, 5); run(8);
    CHECK(in_use(RADIO) && in_use(CODEC), "radio back with another card number");
    unplug(RADIO); unplug(HEADSET); unplug(CODEC); run(10);
    plug(RADIO, 3); plug(HEADSET, 1); plug(CODEC, 2); run(20);
    CHECK(in_use(RADIO) && in_use(CODEC) && !in_use(HEADSET), "USB hub off and on, card numbers swapped: the right devices");

    frozen = 1; n = opens; run(8);
    CHECK(opens > n, "a stream that stands still is opened again");
    run(400); i = opens - n;
    CHECK(i < 40, "but not over and over (%d opens in 200 s)", i);
    frozen = 0; run(10);
    CHECK(in_use(RADIO) && in_use(CODEC), "and works afterwards");

    cards[HEADSET].broken = 1; choose(HEADSET); run(2);
    CHECK(in_use(RADIO) && !in_use(HEADSET), "a chosen device that can't be opened: the radio audio goes on");
    n = inits; run(600);       /* every failed try reads the device list once */
    CHECK(inits - n >= 3 && inits - n < 12, "tried again less and less often (%d tries in 5 min)", inits - n);
    cards[HEADSET].broken = 0; run(130);
    CHECK(in_use(HEADSET), "and used when it works again");
    n = opens; manage_stream(0, 0, 2); run(100);
    CHECK(opens == n && !in_use(RADIO), "closed on request (CW transmit): stays closed");

    choose(CODEC); run(20); unplug(HEADSET); run(20); plug(WEBCAM, cards[HEADSET].number); run(20);
    CHECK(in_use(RADIO) && in_use(CODEC), "another device unplugged, a stranger gets its card number: left alone");
    choose(HEADSET);
    CHECK(in_use(RADIO) && !in_use(WEBCAM), "switch to the unplugged one: the stranger is not opened instead");
    choose(CODEC); run(20); plug(HEADSET, 6); run(20); n = opens; choose(HEADSET);
    CHECK(in_use(RADIO) && in_use(HEADSET), "it is back with another card number: right at the switch, not later");
    choose(CODEC); n = inits; choose(HEADSET); choose(CODEC);
    CHECK(inits == n && in_use(CODEC), "no change of cards: the device list is not read again");
    rc = check_result(NAME " audio"); unlink(file); fflush(NULL); _exit(rc);
}
