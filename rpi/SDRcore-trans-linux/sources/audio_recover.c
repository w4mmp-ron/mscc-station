#include "extern.h"
#include "audio_recover.h"

void Core_Send_Notice(const char *text);

#define GONE 9000               /* + slot: number of a device that is not in the list; each its own */
#define RETRY 6                 /* 3 s, in calls of audio_watch */
#define RETRY_MAX 120           /* 60 s */
#define MAX_TRACK 128

volatile unsigned audio_ticks = 0;
volatile int audio_rescans = 0;
const char *audio_cards_file = "/proc/asound/cards";

static int want = 0, want_dev = -1, want_ch = 2;
static int partner_open = 0, partner_told = 0;
static int radio_lost = 0;
static struct { int *index; int before; int api; char name[256]; } tracked[MAX_TRACK];
static int tracked_count = 0;
static char cards_known[2048], cards_seen[2048];

static void cards_read(char *text, size_t size) {
    FILE *f = fopen(audio_cards_file, "r");
    size_t n = 0;

    if (f != NULL) {
        n = fread(text, 1, size - 1, f);
        fclose(f);
    }
    text[n] = 0;
}

static void device_name(int slot) {
    const PaDeviceInfo *d = Pa_GetDeviceInfo(*tracked[slot].index);
    if (d == NULL || d->name == NULL)
        return;                 /* keep the name it had */
    snprintf(tracked[slot].name, sizeof (tracked[slot].name), "%s", d->name);
    tracked[slot].api = d->hostApi;
}

void audio_track(int *device_index) {
    if (tracked_count >= MAX_TRACK)
        return;
    tracked[tracked_count].index = device_index;
    tracked[tracked_count].before = *device_index;
    tracked[tracked_count].name[0] = 0;
    device_name(tracked_count);
    tracked_count++;
}

int audio_remap(int device) {
    int i;
    for (i = 0; device >= 0 && i < tracked_count; i++)
        if (tracked[i].before == device)
            return *tracked[i].index;
    return device;
}

/* "USB Audio (hw:2,0)" is still the same device as "USB Audio (hw:1,0)". */
static int same_but_card(const char *a, const char *b) {
    const char *x = strstr(a, "(hw:"), *y = strstr(b, "(hw:");
    const char *p, *q;

    if (x == NULL || y == NULL || x - a != y - b || strncmp(a, b, (size_t)(x - a)) != 0)
        return 0;
    p = strchr(x, ',');
    q = strchr(y, ',');
    return p != NULL && q != NULL && strcmp(p, q) == 0;
}

static int find_device(const char *name, int api) {
    int i, j, n = Pa_GetDeviceCount();
    const PaDeviceInfo *d;

    if (name[0] == 0)
        return GONE;
    for (i = 0; i < n; i++)
        if ((d = Pa_GetDeviceInfo(i)) != NULL && d->name != NULL && d->hostApi == api && strcmp(d->name, name) == 0)
            return i;
    for (i = 0; i < n; i++) {
        if ((d = Pa_GetDeviceInfo(i)) == NULL || d->name == NULL || d->hostApi != api || !same_but_card(d->name, name))
            continue;
        for (j = 0; j < tracked_count; j++)     /* not a twin that kept its own card number */
            if (strcmp(tracked[j].name, d->name) == 0)
                break;
        if (j == tracked_count)
            return i;
    }
    return GONE;
}

/* PortAudio reads the list of devices only when it starts. All streams must be closed. */
static void rescan(void) {
    static int found[MAX_TRACK];
    int i;
    PaError e;

    cards_read(cards_known, sizeof (cards_known));
    strcpy(cards_seen, cards_known);
    for (i = 0; i < tracked_count; i++)
        device_name(i);
    Pa_Terminate();
    e = Pa_Initialize();
    for (i = 0; i < tracked_count; i++)
    {
        found[i] = (e == paNoError) ? find_device(tracked[i].name, tracked[i].api) : GONE;
        if (found[i] == GONE)
            found[i] += i;
    }
    for (i = 0; i < tracked_count; i++) {
        tracked[i].before = *tracked[i].index;
        if (tracked[i].name[0] != 0)
            *tracked[i].index = found[i];
    }
    if (want_dev >= 0)
        want_dev = audio_remap(want_dev);
    audio_rescans++;
    print_time();
    fprintf(G_fp_logfile, "[%d] audio. new device list: %d devices%s%s\n", line_number++, (int)Pa_GetDeviceCount(),
            e == paNoError ? "" : ", PortAudio start FAILED: ", e == paNoError ? "" : Pa_GetErrorText(e));
}

int audio_start(const audio_core *c, int device, int channels) {
    static char now[2048];
    int status;

    /* 2026-12-27 (as Windows recv 3.166 / trans 3.187): cards changed since the list was read, for
     * example while another device was in use: "hw:2,0" may be a stranger now. New list, by name. */
    if (tracked_count > 0 && !c->is_open()) {
        cards_read(now, sizeof (now));
        if (strcmp(now, cards_known) != 0) {
            rescan();
            device = audio_remap(device);
        }
    }
    /* trans asks for "no microphone" itself after a failed open: the microphone stays wanted */
    if (!(device < 0 && want && want_dev >= 0 && !partner_open)) {
        want_dev = device;
        want_ch = channels;
        partner_told = 0;
    }
    want = 1;
    status = c->open(device, channels);
    partner_open = (status == 0 && device >= 0);
    if (status != 0 && device >= 0)
        (void)c->open(-1, 2);   /* the caller still hears that it failed */
    return status;
}

void audio_stopped(void) {
    want = 0;
    partner_open = 0;
}

static int partner_present(const audio_core *c) {
    PaStreamParameters p;
    const PaDeviceInfo *d = Pa_GetDeviceInfo(want_dev);

    if (d == NULL)
        return 0;
    memset(&p, 0, sizeof (p));
    p.device = want_dev;
    p.channelCount = want_ch < 1 ? 1 : want_ch > 2 ? 2 : want_ch;
    p.sampleFormat = paFloat32;
    p.suggestedLatency = c->partner_is_input ? d->defaultLowInputLatency : d->defaultLowOutputLatency;
    return Pa_IsFormatSupported(c->partner_is_input ? &p : NULL, c->partner_is_input ? NULL : &p,
            d->defaultSampleRate) == paFormatIsSupported;
}

/* Close all and open again. new_list = 1: with a new device list; 0: only if that is needed. */
static void reopen(const audio_core *c, int new_list) {
    static char now[2048];
    int status;

    c->close();
    cards_read(now, sizeof (now));
    if (strcmp(now, cards_known) != 0)
        new_list = 1;
    if (new_list)
        rescan();
    status = c->open(want_dev, want_ch);
    if (status != 0 && !new_list) {
        rescan();
        status = c->open(want_dev, want_ch);
    }
    partner_open = (status == 0 && want_dev >= 0);
    if (status != 0 && want_dev >= 0)
        status = c->open(-1, 2);
    print_time();
    fprintf(G_fp_logfile, "[%d] audio. opened again: radio I/Q %s, %s %s\n", line_number++,
            status == 0 ? "OK" : "FAILED", c->partner,
            want_dev < 0 ? "not used" : partner_open ? "OK" : "missing");
    fflush(G_fp_logfile);
}

void audio_watch(const audio_core *c) {
    static unsigned last_ticks;
    static int first = 1, inactive, still, still_limit = RETRY, wait_radio;
    static int wait_partner, partner_every = RETRY, partner_tries;
    static char now[2048];
    char text[160];
    int moving, changed, dead = 0;

    if (first) {
        first = 0;
        cards_read(cards_known, sizeof (cards_known));
        strcpy(cards_seen, cards_known);
    }
    moving = (audio_ticks != last_ticks);
    last_ticks = audio_ticks;
    if (!want) {
        inactive = still = wait_radio = wait_partner = partner_tries = 0;
        partner_every = RETRY;
        return;
    }

    if (c->is_open()) {
        wait_radio = 0;
        if (c->stopped_on_purpose()) {
            inactive = still = 0;
        } else {
            inactive = c->streams_active() ? 0 : inactive + 1;
            still = moving ? 0 : still + 1;
            if (moving)
                still_limit = RETRY;
        }
        if (inactive >= 2 || still >= still_limit) {
            print_time();
            fprintf(G_fp_logfile, "[%d] audio. stream %s: opening it again\n", line_number++,
                    inactive >= 2 ? "stopped by itself" : "stands still");
            if (inactive < 2)
                still_limit = still_limit * 2 > RETRY_MAX ? RETRY_MAX : still_limit * 2;       /* a cable nobody writes to can stand still for long */
            dead = 1;
        }
    } else if (wait_radio-- <= 0) {
        dead = 1;
    }

    if (dead) {
        inactive = still = 0;
        reopen(c, 0);
        wait_radio = RETRY;
        wait_partner = RETRY;
        partner_every = RETRY;
        partner_tries = 0;
    } else if (want_dev >= 0 && !partner_open && c->is_open() && --wait_partner <= 0) {
        /* The radio runs alone. Trying the partner interrupts it, so only when there is a reason. */
        cards_read(now, sizeof (now));
        changed = strcmp(now, cards_known) != 0 && strcmp(now, cards_seen) == 0;    /* and settled */
        strcpy(cards_seen, now);
        if (changed) {
            partner_every = RETRY;
            partner_tries = 0;
        }
        wait_partner = RETRY;
        if (c->transmitting()) {
            ;
        } else if (changed || (partner_tries == 0 && Pa_GetDeviceInfo(want_dev) == NULL)) {
            reopen(c, 1);
            partner_tries++;
        } else if (partner_present(c)) {
            reopen(c, 0);
            partner_tries++;
            if (!partner_open) {
                wait_partner = partner_every;
                partner_every = partner_every * 2 > RETRY_MAX ? RETRY_MAX : partner_every * 2;
            }
        }
    }

    if (!c->is_open()) {
        if (!radio_lost)
            Core_Send_Notice("RADIO AUDIO LOST\nTRYING TO GET IT BACK");
        radio_lost = 1;
        return;
    }
    if (radio_lost)
        Core_Send_Notice("The radio audio is back.");
    radio_lost = 0;
    if (want_dev >= 0 && !partner_open && !partner_told) {
        partner_told = 1;
        snprintf(text, sizeof (text), "%s NOT AVAILABLE\nMSCC goes on without it and keeps trying", c->partner);
        Core_Send_Notice(text);
    } else if (partner_open && partner_told) {
        partner_told = 0;
        snprintf(text, sizeof (text), "%s is back.", c->partner);
        Core_Send_Notice(text);
    }
}
