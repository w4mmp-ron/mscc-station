/********************** SDRdemo *************************
 *	SDR Demo using Multus SDR LLC Hardware				*
 *	SDRcore engine inclusions provided under license	*
 *	from James L Barber, AKA Silicon Pixels, Spokane	*
 *	Radio et al											*
 *********************************************************/
#ifndef RON   /* the Pi Makefile already passes -DRON */
#define RON
#endif
#include "extern.h"
#include "remote_mic.h"
#include "cw_carrier.h"
#include "vox.h"
#include "mme_list.h"
//#include "sdrcoretx.h"
//#include "dsputils.h"
//#include "commands.h"


#define PA_SAMPLE_TYPE      paFloat32
#define NO_INPUT_DEVICE 100
#define MAX_NULL 38
typedef float SAMPLE;
int modeChanged = FALSE;
int inputchannels = 0;
int myAudioAPItype = 0;
sp_float *inbuffer, *outbuffer;
sp_float wold = 0;
sp_cplx incplx[4097];
sp_cplx outcplx[4096];
float volumeLevel = -0.0f; //Start with the volume muted.

char G_l_path[MAX_PATH] = { 0 };

state mystate;
PaStream *stream;
alc_state alcstate;
micproc_state micstate;

const PaDeviceInfo* lpInfo;
PaStreamParameters inputParameters, outputParameters;

#ifdef RON
#define MAX_INPUT_DEVICES 50
//For the UDP_Thread
pthread_t p_UDP_thread;
int UDP_thread_rc;

//For the flusher Thread
pthread_t p_Flusher_thread;
int Flusher_thread_rc;

int G_all_threads_run = 0;
uint8_t G_network_initialized = 0;

pthread_t p_Overdriven_thread;
int Overdriven_thread_rc;


pthread_t p_ALC_Meter_thread;
int ALC_Meter_thread_rc;

pthread_t p_Drive_thread;
pthread_t p_CW_Carrier_thread;   /* cw-carrier (Pi 0991a328) */
pthread_t p_VOX_thread;          /* VOX (3.172) */
int Drive_thread_rc;

FILE *G_fp_logfile;
int line_number = 0;
int G_input_device_index = NO_INPUT_DEVICE;
int G_digital_input_device_index = NO_INPUT_DEVICE;
struct input_devices G_input_devices[MAX_INPUT_DEVICES];
struct input_devices G_digital_input_devices[MAX_INPUT_DEVICES];

sp_float G_mic_volume = 0.5f;
uint16_t G_VU_value = 0;
sp_float G_peak = 0.0f;
sp_float iMult = 1.0f;
sp_float qMult = 1.0f;
sp_float iqPhaseSin = 0.0f;   /* trans 3.150: TX I/Q phase correction, 0 deg = no change */
sp_float iqPhaseCos = 1.0f;
uint8_t G_DSP_Busy = FALSE;
int G_null_count = 0;
volatile int G_tx_mic_gate_samples = 0;
volatile int G_tx_mic_fade_samples = 0;   /* trans 3.153: fade-in after the gate */
uint8_t transmit = TRUE;
#endif

/****** NOTE: Declared external in other modules and used as a global ******/
state mystate;

static int sdrAudioCallback(const void *inputBuffer, void *outputBuffer,
        unsigned long framesPerBuffer,
        const PaStreamCallbackTimeInfo* timeInfo,
        PaStreamCallbackFlags statusFlags,
        void *userData);

static int gNumNoInputs = 0;
volatile LONG G_audio_callbacks = 0;   /* 3.187: counts while the sound devices run (watch_mic) */

/*
 * trans 3.149: TX audio low-pass before the AM/SSB modulator.
 * ssb_modulate() mixes the mic audio to the 12 kHz IF as double sideband and the IF filter
 * then keeps one side. The side that becomes the RF image comes from mic audio at
 * 12 kHz + IF offset: about 21-24 kHz for LSB (IF 9.3-11.9 kHz) and 24-27 kHz for USB.
 * Nothing removed that audio, and a 48 kHz mic resampled to 96 kHz has hiss up to ~23.5 kHz,
 * so LSB showed an image almost as strong as the signal (40 m, 10-30). 8th-order Butterworth
 * low-pass, fc 6 kHz at fs 96 kHz: -0.9 dB at 5.5 kHz, -100 dB at 21.3 kHz. Simulated image
 * rejection without/with: LSB 1.3 / 105 dB, USB 11 / 126 dB.
 */
static const double tx_lpf_sos[4][5] = {    /* b0 b1 b2 a1 a2, fs = 96 kHz */
    { 8.881993221155e-07, 1.776398644231e-06, 8.881993221155e-07, -1.343502062906e+00, 4.541961539664e-01 },
    { 1.0, 2.0, 1.0, -1.401739933120e+00, 5.172323704475e-01 },
    { 1.0, 2.0, 1.0, -1.523789873410e+00, 6.493382738637e-01 },
    { 1.0, 2.0, 1.0, -1.719392914169e+00, 8.610574795347e-01 },
};
static double tx_lpf_z[4][2];

static void tx_audio_lowpass(sp_cplx *samps, int n) {
    int k, s;
    for (k = 0; k < n; k++) {
        double x = samps[k].real;
        for (s = 0; s < 4; s++) {   /* direct form II transposed */
            const double *c = tx_lpf_sos[s];
            double y = c[0] * x + tx_lpf_z[s][0];
            tx_lpf_z[s][0] = c[1] * x - c[3] * y + tx_lpf_z[s][1];
            tx_lpf_z[s][1] = c[2] * x - c[4] * y;
            x = y;
        }
        samps[k].real = (sp_float) x;
        samps[k].imag = (sp_float) x;   /* framesToComplex() feeds the same audio to both */
    }
}

/* This routine will be called by the PortAudio engine when audio is needed.
 ** It may be called at interrupt level on some machines so don't do anything
 ** that could mess up the system like calling malloc() or free().
 */
static int sdrAudioCallback(const void *inputBuffer, void *outputBuffer,
        unsigned long framesPerBuffer,
        const PaStreamCallbackTimeInfo* timeInfo,
        PaStreamCallbackFlags statusFlags,
        void *userData) {
    SAMPLE *out = (SAMPLE*) outputBuffer;
    const SAMPLE *in = (const SAMPLE*) inputBuffer;
    static SAMPLE remote_buf[4096 * 2];
    int mic_channels;
    int two_tone;       /* trans 3.155 */
    unsigned int i;
    (void) timeInfo; /* Prevent unused variable warnings. */
    (void) statusFlags;
    (void) userData;
    (void) in;

    G_audio_callbacks++;
    G_DSP_Busy = TRUE;
    /*
     * REMOTE_AUDIO (2) / REMOTE_DIGITAL_AUDIO (3) → MSA1 UDP mic.
     * Digital (0) uses PortAudio digi capture; Phones (1) local mic.
     */
    if ((G_audio_mode == REMOTE_AUDIO || G_audio_mode == REMOTE_DIGITAL_AUDIO) &&
        remote_mic_ready() &&
        framesPerBuffer <= 4096u) {
        remote_mic_fill_stereo_96k(remote_buf, (unsigned)framesPerBuffer);
        inbuffer = remote_buf;
        outbuffer = (sp_float*) outputBuffer;
        mic_channels = 2;
    } else if (inputBuffer == NULL) {
        if (framesPerBuffer <= 4096u) {
            static SAMPLE zero_in[4096 * 2]; /* zero-initialised: TUNE/CW still make I/Q */
            inbuffer = zero_in;
            outbuffer = (sp_float*) outputBuffer;
            mic_channels = 1;
        } else {
            for (i = 0; i < framesPerBuffer; i++) {
                *out++ = 0; /* left - silent */
                *out++ = 0; /* right - silent */
            }
            gNumNoInputs += 1;
            G_DSP_Busy = FALSE;
            return paContinue;
        }
    } else {
        inbuffer = (sp_float*) inputBuffer;
        outbuffer = (sp_float*) outputBuffer;
        mic_channels = inputchannels;
    }
    /* VOX (3.172): raw mic peak + 50 ms delay in voice modes, only while VOX is on */
    inbuffer = (sp_float *) vox_process((const float *) inbuffer, framesPerBuffer, mic_channels);
    /*
            Mux samples into complex struct array. The "custom" typedef is to avoid consistency issues
            across compilers with COMPLEX.
     */
    framesToComplex(inbuffer, incplx, outcplx, framesPerBuffer, mic_channels);
    /*
     * Local key-up gate. Unmute is immediate, but the VAC buffer still holds
     * pre-tone samples. Drop whole callbacks until the sample budget is spent.
     * Remote audio is filled above and is not gated.
     */
    if (G_tx_mic_gate_samples > 0 &&
        (G_audio_mode == DIGITAL_AUDIO || G_audio_mode == OPERATOR_AUDIO)) {
        int gate = G_tx_mic_gate_samples;
        int left = gate - (int) framesPerBuffer;
        if (left < 0)
            left = 0;
        for (i = 0; i < framesPerBuffer; i++) {
            incplx[i].real = 0.0f;
            incplx[i].imag = 0.0f;
        }
        if (G_tx_mic_gate_samples == gate)
            G_tx_mic_gate_samples = left;
    } else if (G_tx_mic_fade_samples > 0 &&
        (G_audio_mode == DIGITAL_AUDIO || G_audio_mode == OPERATOR_AUDIO)) {
        /* trans 3.153: linear fade-in over TX_MIC_FADE_MS after the gate */
        int total = (int) ((TX_MIC_FADE_MS / 1000.0f) * mystate.samplerate);
        int left = G_tx_mic_fade_samples;
        if (total < 1)
            total = 1;
        for (i = 0; i < framesPerBuffer; i++) {
            sp_float g = 1.0f;
            if (left > 0) {
                g = 1.0f - (sp_float) left / (sp_float) total;
                if (g < 0.0f) g = 0.0f;
                left--;
            }
            incplx[i].real *= g;
            incplx[i].imag *= g;
        }
        G_tx_mic_fade_samples = left;
    }
    /* trans 3.155: 2 TONE (client 0x88 = 1, USB / LSB only) replaces the mic audio here, so it
     * takes the voice path below: audio LPF, SSB modulator, drive and ALC. No speech processor. */
    two_tone = mystate.twoToneFlag && ((mystate.opmode == MODE_USB) || (mystate.opmode == MODE_LSB));
    if (two_tone) {
        twoToneAudio(incplx, (int) framesPerBuffer, G_tx_mode == TRUE);
    } else if ((mystate.opmode == MODE_AM) || (mystate.opmode == MODE_LSB) ||
        (mystate.opmode == MODE_USB) || (mystate.opmode == MODE_FM)) {
        doMicProc(incplx, framesPerBuffer);
    }
    //if ((G_tx_mode == 1) || G_QSK) {
    if (mystate.opmode != MODE_FM)
        fm_modulate_reset();   /* 3.166: FM filters start clean on the next FM block */
    if (G_mode != 'T' && G_null_count++ < MAX_NULL) {
        null_modulate(incplx); // no mode, zero out IQ stream for no output
        fastconv(incplx, outcplx, (int) framesPerBuffer);
    } else if (mystate.opmode == MODE_FM) {
        /*
         * NFM: modulate then send I/Q directly. The SSB overlap-save FIR
         * (fastconv) amplitude-modulates/phase-scrambles FM and made the
         * SA look like a carrier/SSB instead of Bessel FM.
         */
        fm_modulate(incplx);
        for (i = 0; i < framesPerBuffer; i++) {
            outcplx[i].real = incplx[i].real * mystate.txPower;
            outcplx[i].imag = incplx[i].imag * mystate.txPower;
        }
    } else {
        /**************************** AM and SSB modulators *********************************/
        /* trans 3.149: remove mic audio that would land in the opposite (image) sideband */
        if ((mystate.opmode == MODE_AM) || (mystate.opmode == MODE_LSB) || (mystate.opmode == MODE_USB))
            tx_audio_lowpass(incplx, (int) framesPerBuffer);
        if (mystate.opmode == MODE_AM) am_modulate(incplx);
        if (mystate.opmode == MODE_LSB) ssb_modulate(incplx);
        if (mystate.opmode == MODE_USB) ssb_modulate(incplx);
        if (mystate.opmode == MODE_TUNE) tune_modulate(incplx);
        if (mystate.opmode == MODE_CW) tune_modulate(incplx);
        fastconv(incplx, outcplx, (int) framesPerBuffer);
    }

    /*
            De-mux samples back into packed I-Q-I-Q-I-Q format. In case there's any question,
            Q should lead I by 90 degrees.
     */
    for (i = 0; i < framesPerBuffer; i++) {
        sp_float oi = outcplx[i].real * iMult;
        /* trans 3.150: Q turned by the per-band phase correction (Ron, Pi dcdebbc) */
        sp_float oq = (outcplx[i].imag * iqPhaseCos + outcplx[i].real * iqPhaseSin) * qMult;
        *outbuffer = oi;
        outbuffer++;
        *outbuffer = oq;
        outbuffer++;
    }
    /* cw-carrier (Pi 0991a328): steady CW carrier (not the null-modulated start) -> 96-frame ring */
    if (mystate.opmode == MODE_CW && !(G_mode != 'T' && G_null_count <= MAX_NULL))
        cw_carrier_capture((const float *)outputBuffer, framesPerBuffer);
    G_DSP_Busy = FALSE;
    return paContinue;
}

/* Valid record → PortAudio device, else -1 (output-only I/Q). */
int mic_dev(const struct input_devices *t, int idx, int *ch) {
    if (idx < 0 || idx >= MAX_INPUT_DEVICES || t[idx].num_channels < 1) {
        *ch = 0;
        return -1;
    }
    *ch = t[idx].num_channels;
    return t[idx].device_index;
}

/* cw-carrier (Pi 0991a328): the null-modulated flush after transmit (MAX_NULL callbacks) is done.
 * The stream runs until then, so the flush stays after transmit and the next transmit
 * doesn't start with it. */
int trans_null_flush_done(void) {
    return (G_mode == 'T') || (G_null_count > MAX_NULL);
}

static int manage_stream_locked(int start_stop, int device, int channels);

/* 3.177 (Ron 2026-12-13): the mic stream now open (device, channels), -1 = none. */
static int g_open_dev = -1, g_open_ch = 0;

/* 3.177: 1 when a stream with this mic device and channel count is already running.
 * The client sends "audio device" 3 times in 2 s at connect; each one stopped and restarted
 * the full-duplex stream, and that burst sometimes jammed Ron's USB mic at full scale
 * (only an unplug cleared it). Same mode + same mic = leave the stream alone. */
int manage_stream_same_mic(int device, int channels) {
    int same;
    if (channels > 2) channels = 2;
    pthread_mutex_lock(&g_stream_lock);
    same = (device >= 0 && channels > 0 && g_open_dev == device && g_open_ch == channels);
    pthread_mutex_unlock(&g_stream_lock);
    return same;
}

/* cw-carrier (Pi 0991a328): every stream open / close holds g_stream_lock
 * (CW_Carrier_thread starts / stops the same stream). */
int manage_stream(int start_stop, int device, int channels) {
    int status;
    pthread_mutex_lock(&g_stream_lock);
    status = manage_stream_locked(start_stop, device, channels);
    pthread_mutex_unlock(&g_stream_lock);
    return status;
}

/* ---- 3.187 (2026-12-27): sound devices by name ----
 * trans listed the devices once at start and kept their numbers. The mic and the I/Q to the radio are
 * one stream: with the headset unplugged that stream died and nothing was transmitted any more, RADE
 * and TUN included, until the next connect; and when Windows renumbered the devices, another mic was
 * opened. Now: the list is made again when it changed, a stream that stopped by itself is opened
 * again, and without its mic it runs output-only until that mic is back. Never another device (a
 * missing Digital mic still means the Phones mic, as before). All of it under g_stream_lock. */
extern void clear_input_devices(void);
extern void build_input_devices(int device_index);
extern void build_digital_input_devices(int device_index);
#ifndef DEAD_MS              /* the tests use shorter times */
#define DEAD_MS 2000        /* no callback for this long = the stream died */
#define LOOK_MS 2000        /* look at the Windows list */
#define RETRY_MS 10000      /* device is listed but did not open */
#endif

static int stream_running = FALSE;
static char g_list[MME_LIST_LEN];       /* the Windows list the device numbers belong to */
static int g_digital = 0;               /* what open_mic was asked for */
static int g_wanted = 0;                /* a stream should be running */
static int g_mic_known[2];              /* this mic was there at some time */
static int g_no_mic = 0;                /* the wanted mic is not in the stream */
static int g_open_failed = 0;           /* a listed device did not open */
static uint64_t g_alive_ms = 0, g_look_ms = 0, g_try_ms = 0;
static LONG g_seen_callbacks = 0;

static int list_changed(void) {
    static char now[MME_LIST_LEN];
    mme_list(now);
    return strcmp(now, g_list) != 0;
}

static void note_known_mics(void) {
    if (G_input_device_index != NO_INPUT_DEVICE) g_mic_known[0] = 1;
    if (G_digital_input_device_index != NO_INPUT_DEVICE) g_mic_known[1] = 1;
}

/* New device numbers. No stream may be open. 0 = ok and the radio's I/Q output is there. */
static int relist_devices(void) {
    int j, n, mme = -1, radio = -1;
    PaError err;

    note_known_mics();
    print_time();
    fprintf(G_fp_logfile, "[%d] sound devices: Windows list read again\n", line_number++);
    Pa_Terminate();
    mme_list(g_list);
    clear_input_devices();
    G_input_device_index = NO_INPUT_DEVICE;
    G_digital_input_device_index = NO_INPUT_DEVICE;
    err = Pa_Initialize();
    if (err != paNoError) {
        print_time();
        fprintf(G_fp_logfile, "[%d] sound devices: Pa_Initialize FAILED: %s\n", line_number++, Pa_GetErrorText(err));
        g_list[0] = '\0';
        return err;
    }
    for (j = 0; j < Pa_GetHostApiCount(); j++)
        if (!strncmp("MME", Pa_GetHostApiInfo(j)->name, 3))
            mme = j;
    n = Pa_GetDeviceCount();
    for (j = 0; j < n; j++) {
        lpInfo = Pa_GetDeviceInfo((PaDeviceIndex)j);
        if (lpInfo == NULL || lpInfo->hostApi != mme)
            continue;
        build_input_devices((PaDeviceIndex)j);
        build_digital_input_devices((PaDeviceIndex)j);
        if (strstr(lpInfo->name, "Multus") && lpInfo->maxOutputChannels >= 2)
            radio = j;
    }
    note_known_mics();
    if (radio < 0) {
        print_time();
        fprintf(G_fp_logfile, "[%d] sound devices: the radio's I/Q output is not there\n", line_number++);
        return paInvalidDevice;
    }
    outputParameters.device = radio;
    return 0;
}

static int open_mic_locked(void) {
    int dev, ch = 0, status, digital;

    g_wanted = 1;
    g_no_mic = 0;
    g_open_failed = 0;
    g_try_ms = GetTickCount64();
    if (!stream_running && list_changed() && relist_devices() != 0) {
        g_open_failed = 1;
        return paInvalidDevice;
    }
    note_known_mics();
    digital = g_digital && g_mic_known[1];  /* no Digital mic at all: the Phones mic */
    dev = digital ? mic_dev(G_digital_input_devices, G_digital_input_device_index, &ch)
                  : mic_dev(G_input_devices, G_input_device_index, &ch);
    print_time();
    fprintf(G_fp_logfile, "[%d] sound devices: %s mic -> %d '%s'\n", line_number++, digital ? "Digital" : "Phones", dev,
        dev < 0 ? "NOT THERE" : digital ? G_digital_input_devices[G_digital_input_device_index].name
                                        : G_input_devices[G_input_device_index].name);
    status = manage_stream_locked(1, dev, ch);
    if (status != 0 && dev >= 0) {
        g_open_failed = 1;
        dev = -1;
        status = manage_stream_locked(1, -1, 0);
    }
    if (status != 0)
        g_open_failed = 1;
    else if (dev < 0) {
        g_no_mic = 1;
        print_time();
        fprintf(G_fp_logfile, "[%d] sound devices: the radio runs without this mic until it is back\n", line_number++);
    }
    g_alive_ms = GetTickCount64();
    fflush(G_fp_logfile);
    return status;
}

/* Start the I/Q stream with the Phones (0) or Digital (1) mic. */
int open_mic(int digital) {
    int status;
    pthread_mutex_lock(&g_stream_lock);
    g_digital = digital;
    status = open_mic_locked();
    pthread_mutex_unlock(&g_stream_lock);
    return status;
}

/* Main loop, every 100 ms. */
void watch_mic(void) {
    uint64_t now = GetTickCount64();
    LONG calls;
    int dead, again = 0;

    pthread_mutex_lock(&g_stream_lock);
    calls = G_audio_callbacks;
    if (!stream_running || calls != g_seen_callbacks || cw_carrier_stopped()) {
        g_seen_callbacks = calls;
        g_alive_ms = now;
    }
    dead = stream_running && now - g_alive_ms >= DEAD_MS;
    /* the mic is back: not in the middle of a transmission */
    if (g_wanted && !dead && (g_no_mic || g_open_failed) && now - g_look_ms >= LOOK_MS &&
        (G_tx_mode == FALSE || !stream_running)) {
        g_look_ms = now;
        again = list_changed() || (g_open_failed && now - g_try_ms >= RETRY_MS);
    }
    if (dead || again) {
        print_time();
        fprintf(G_fp_logfile, "[%d] sound devices: %s\n", line_number++,
            dead ? "the sound stream stopped by itself, opening it again" : "trying the mic again");
        if (stream_running) {
            if (dead)
                (void)Pa_AbortStream(stream);
            (void)manage_stream_locked(0, -1, 0);
        }
        g_list[0] = '\0';      /* read the list again in any case */
        (void)open_mic_locked();
    }
    pthread_mutex_unlock(&g_stream_lock);
}

static int manage_stream_locked(int start_stop, int device, int channels) {
    PaError err = 0;
    int status = 0;

    if (channels > 2) {
        print_time();
        fprintf(G_fp_logfile, "[%d] Main Thread. manage_stream. Device %d. Channel Number: %d greater than 2. Setting channels to 2.\n",
            line_number++, device, channels);
        channels = 2;
    }
    if (start_stop == TRUE) {
        if (stream_running == FALSE) {
            print_time();
            fprintf(G_fp_logfile, "[%d] Main Thread. manage_stream. STARTED. stream_running: %d Device: %d, Channels %d\n",
                line_number++, stream_running,device, channels);
            print_time();
            fprintf(G_fp_logfile, "[%d] Main Thread. manage_stream. starting stream.  Device: %d, Channels %d\n",
                line_number++, device, channels);
            if (device < 0 || channels < 1) {
                inputchannels = 0;
                print_time();
                fprintf(G_fp_logfile, "[%d] Main Thread. manage_stream. OUTPUT-ONLY I/Q (no mic)\n",
                    line_number++);
                err = Pa_IsFormatSupported(NULL, &outputParameters, 96000);
                if (err != paNoError) {
                    const PaHostErrorInfo* format_error = Pa_GetLastHostErrorInfo();
                    print_time();
                    fprintf(G_fp_logfile, "[%d] Main Thread.  manage_stream.  Pa_IsFormatSupported FAILED. Device: %d, Channels %d, error: %s\n",
                        line_number++, device, channels,
                        (format_error && format_error->errorText) ? format_error->errorText : "");
                }
                else {
                    err = Pa_OpenStream(
                        &stream,
                        NULL,
                        &outputParameters,
                        (int)mystate.samplerate,
                        mystate.frames,
                        0,
                        sdrAudioCallback,
                        NULL);
                    if (err != paNoError) {
                        const PaHostErrorInfo* lpError = Pa_GetLastHostErrorInfo();
                        print_time();
                        fprintf(G_fp_logfile, "[%d] Main Thread. manage_stream. Open Stream Failed: PA ERROR: %s\n",
                            line_number++, (lpError && lpError->errorText) ? lpError->errorText : "");
                    }
                    else {
                        err = Pa_StartStream(stream);
                        if (err != paNoError) {
                            const PaHostErrorInfo* lpError = Pa_GetLastHostErrorInfo();
                            print_time();
                            fprintf(G_fp_logfile, "[%d] Main Thread. manage_stream. Start Stream Failed: PA ERROR: %s\n",
                                line_number++, (lpError && lpError->errorText) ? lpError->errorText : "");
                            Pa_CloseStream(stream);
                        }
                    }
                }
            }
            else {
            inputParameters.device = device;
            inputParameters.channelCount = channels;
            inputParameters.sampleFormat = PA_SAMPLE_TYPE;
            inputParameters.suggestedLatency = Pa_GetDeviceInfo(outputParameters.device)->defaultLowOutputLatency;
            inputParameters.hostApiSpecificStreamInfo = NULL;
            inputchannels = channels;
            err = Pa_IsFormatSupported(&inputParameters, &outputParameters, 96000);
            if (err != paNoError) {
                const PaHostErrorInfo* format_error = Pa_GetLastHostErrorInfo();
                print_time();
                fprintf(G_fp_logfile, "[%d] Main Thread.  manage_stream.  Pa_IsFormatSupported FAILED. Device: %d, Channels %d, error: %s\n",
                    line_number++, device, channels,
                    (format_error && format_error->errorText) ? format_error->errorText : "");
            }
            else {
                err = Pa_OpenStream(
                    &stream,
                    &inputParameters,
                    &outputParameters,
                    (int)mystate.samplerate,
                    mystate.frames,
                    0, /* paClipOff, */ /* we won't output out of range samples so don't bother clipping them */
                    sdrAudioCallback,
                    NULL);
                if (err != paNoError) {
                    const PaHostErrorInfo* lpError = Pa_GetLastHostErrorInfo();
                    print_time();
                    fprintf(G_fp_logfile, "[%d] Main Thread. manage_stream. Open Stream Failed: PA ERROR: %s\n",
                        line_number++, (lpError && lpError->errorText) ? lpError->errorText : "");
                }
                else {
                    err = Pa_StartStream(stream);
                    if (err != paNoError) {
                        const PaHostErrorInfo* lpError = Pa_GetLastHostErrorInfo();
                        print_time();
                        fprintf(G_fp_logfile, "[%d] Main Thread. manage_stream. Start Stream Failed: PA ERROR: %s\n",
                            line_number++, (lpError && lpError->errorText) ? lpError->errorText : "");
                        Pa_CloseStream(stream);
                    }
                }
            }
            }
        }
        if (err != paNoError)
            stream = NULL;
        else {
            stream_running = TRUE;
            g_open_dev = (device < 0 || channels < 1) ? -1 : device;   /* 3.177 */
            g_open_ch = (device < 0 || channels < 1) ? 0 : channels;
        }
    }
    else {
        g_wanted = 0;
        if (stream_running == TRUE) {
            print_time();
            fprintf(G_fp_logfile, "[%d] Main Thread. manage_stream. STARTED.  stream_running: %d, Device: %d, Channels %d\n",
                line_number++, stream_running,device, channels);
            print_time();
            fprintf(G_fp_logfile, "[%d] Main Thread. manage_stream. Stoping Stream.  New device: %d, New Channels %d\n",
                line_number++, device, channels);
            Pa_StopStream(stream);
            Pa_CloseStream(stream);
            stream = NULL;
            stream_running = FALSE;
            g_open_dev = -1;   /* 3.177 */
            g_open_ch = 0;
        }
        else {
            print_time();
            fprintf(G_fp_logfile, "[%d] Main Thread. manage_stream. STARTED. start_stop: %d, stream_running: %d\n",
                line_number++, start_stop, stream_running);
            err = 0;
        }
    }
    status = err;
    print_time();
    fprintf(G_fp_logfile, "[%d] Main Thread. manage_stream.  FINISHED. stream_running: %d, status: %d\n", 
                        line_number++, stream_running,status);
    return status;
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
    //printf("My_getenv \n");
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

/************************************* MAIN *********************************************/
/* 2026-11-19 (Pi fb60810e): version tag for mscc status, which reads it from the file.
 * Same text in the log. */
#define MSCC_VSTR_(x) #x
#define MSCC_VSTR(x) MSCC_VSTR_(x)
static const char mscc_version_tag[] =
    "MSCC-VERSION sdrcore-trans " MSCC_VSTR(VERSION_MAJOR) "." MSCC_VSTR(VERSION_MINOR);

int main(int argc, char **argv) {

    PaError err;
    int key = 0;
    float temp;
    int status;
    long t = 0;
    int log_status;
    int sound_ini_status = 0;
    int power_ini_status = 0;
    int ini_status = 0;
    int j = 0;
    /************ DSP parameters *****************/
    mystate.overdriven = 0; // TX overdriven flag
    mystate.nfft = 2048; // # of FFT bins
    mystate.filtertaps = 1000; // # of taps in IF filterl
    mystate.samplerate = SAMPLERATE;
    mystate.frames = mystate.nfft - mystate.filtertaps; // frames per buffer
    mystate.opmode = MODE_LSB;
    mystate.txPower = 1.0f; // TX power 0-1.0 = 0-100%
    mystate.lo1_freq = 12000.0f; // MUST be set before setFilterOffsets() is called
    setFilterOffsets(75.0f, 2700.0f); // Set default TX filter parms
    mystate.iqReversed = TRUE; // Yes Virginia, we're reversed...
    mystate.amCarrier = 0.25f; // Starting value for AM carrier
    temp = 0.0f;

    //************** SET # OF CHANNELS TO USE ON TX HERE **************//
    inputchannels = 1;

    /******* Init DSP ******/
    initDSP(TRUE); // 1st-time startup

    log_status = Open_log_file();
    if (log_status) {
        print_time();
        fprintf(G_fp_logfile, "[%d] Main Thread. SDRcore Log file opened\n", line_number++);
    } else {
        MessageBox(NULL, L"Log file open failed. SDRcore-trans is terminating", L"SDRcore-recv", MB_OK);
        G_all_threads_run = 0;
        exit(1);
    }
    G_all_threads_run = 1;
    print_time();
    fprintf(G_fp_logfile, "[%d] Main Thread - sdrcore-trans. starting. Compile Date %s, Compile Time %s (digital line 2.5, mic 1.3, USB=TUNE, remote lerp, alc dB)\n", line_number++,
            COMPILE_DATE, COMPILE_TIME);
    print_time();
    fprintf(G_fp_logfile, "[%d] Main Thread - %s\n", line_number++, mscc_version_tag);

    power_ini_status = check_for_power_ini_file();
    if (power_ini_status == 1) {
        print_time();
        fprintf(G_fp_logfile, "[%d] Main Thread. power.ini file exists\n", line_number++);
    } else {
        //Power.ini does not exist. create it.
        print_time();
        fprintf(G_fp_logfile, "[%d] Main Thread. power.ini file does not exist. File will be created\n", line_number++);
        build_power_levels();
        Update_Proficio_User_Power_ini();
    }
       
    print_time();
    fprintf(G_fp_logfile, "[%d] Main Thread.  Starting UDP Thread\n", line_number++);
    UDP_thread_rc = pthread_create(&p_UDP_thread, NULL, UDP_Thread, (void *) t);
    if (UDP_thread_rc) {
        print_time();
        fprintf(G_fp_logfile, "[%d} Main Thread. Start up of UDP thread failed, return code from pthread_create() is %d\n", line_number++, UDP_thread_rc);
    }
    print_time();
    fprintf(G_fp_logfile, "[%d] Main Thread. SDRcore Starting Flusher Thread\n", line_number++);
    Flusher_thread_rc = pthread_create(&p_Flusher_thread, NULL, Flusher_thread, (void *) t);
    if (Flusher_thread_rc) {
        print_time();
        fprintf(G_fp_logfile, "[%d] Main Thread. Start up of Flusher thread failed, return code from pthread_create() is %d\n", line_number++, Flusher_thread_rc);
    }
    print_time();
    fprintf(G_fp_logfile, "[%d] Main Thread. SDRcore Starting Overdriven Thread\n", line_number++);
    Overdriven_thread_rc = pthread_create(&p_Overdriven_thread, NULL, Overdriven_thread, (void *) t);
    if (Overdriven_thread_rc) {
        print_time();
        fprintf(G_fp_logfile, "[%d] Main Thread. Start up of Overdriven thread failed, return code from pthread_create() is %d\n", line_number++, Flusher_thread_rc);
    }
    print_time();
    fprintf(G_fp_logfile, "[%d] Main Thread. SDRcore Starting VU Thread\n", line_number++);
    ALC_Meter_thread_rc = pthread_create(&p_ALC_Meter_thread, NULL, ALC_Meter_thread, (void *) t);
    if (ALC_Meter_thread_rc) {
        print_time();
        fprintf(G_fp_logfile, "[%d] Main Thread. Start up of VU thread failed, return code from pthread_create() is %d\n", line_number++, Flusher_thread_rc);
    }
    print_time();
    fprintf(G_fp_logfile, "[%d] Main Thread. SDRcore Starting Drive_Manager Thread\n", line_number++);
    /* cw-carrier (Pi 0991a328): idle until ms-sdr sends CMD_SET_CW_CARRIER 1 */
    if (pthread_create(&p_CW_Carrier_thread, NULL, CW_Carrier_thread, NULL) != 0) {
        print_time();
        fprintf(G_fp_logfile, "[%d] Main Thread. Start up of CW_Carrier thread failed\n", line_number++);
    }
    /* VOX (3.172): idle until ms-sdr sends CMD_VOX on */
    if (pthread_create(&p_VOX_thread, NULL, VOX_thread, NULL) != 0) {
        print_time();
        fprintf(G_fp_logfile, "[%d] Main Thread. Start up of VOX thread failed\n", line_number++);
    }
    Drive_thread_rc = pthread_create(&p_Drive_thread, NULL, Drive_Manager, (void *) t);
    if (Drive_thread_rc) {
        print_time();
        fprintf(G_fp_logfile, "[%d] Main Thread. Start up of Drive_Manager thread failed, return code from pthread_create() is %d\n", line_number++, Flusher_thread_rc);
    }
    
    Get_Operator_Sound_Device();
    Get_Digital_Sound_Device();

    /******************************************************************/
    mme_list(g_list);
    err = Pa_Initialize();
    if (err != paNoError) return -1; //goto error;

    // Get # of host API's supported on THIS machine at THIS time.
    const PaHostApiInfo* lpApiInfo;
    PaHostApiIndex hostApiCount;
    int apiTypeMME = 9999;
    int apiTypeDSOUND = 9999;
    int apiTypeWDMKS = 9999;
    int apiTypeWASAPI = 9999;
    int apiTypeASIO = 9999;
    int apiTypeALSA = 9999;

    hostApiCount = Pa_GetHostApiCount();

    for (j = 0; j < hostApiCount; j++) {
        lpApiInfo = Pa_GetHostApiInfo(j);
        if (!strncmp("MME", lpApiInfo->name, 3)) {
            apiTypeMME = j;
        }
    }

    /***** Set audio API type here. Eventually this should be abstracted to a choice on the GUI *****/
    //myAudioAPItype = apiTypeALSA;

    PaDeviceIndex devCount = Pa_GetDeviceCount();

    PaDeviceIndex recordDevice = 0;
    PaDeviceIndex playDevice = 0;

    // Get device count, go through devices looking for desired output device
    for (int j = 0; j < devCount; j++) {
        lpInfo = Pa_GetDeviceInfo((PaDeviceIndex) j);
        if (lpInfo->hostApi == apiTypeMME) {
            //print_time();
            //fprintf(G_fp_logfile, "[%d] main. Pa_GetDeviceInfo. j: %d, name: %s, channels: %d\n",
            //    line_number++, j, lpInfo->name, lpInfo->maxInputChannels);
            build_input_devices((PaDeviceIndex)j);
            build_digital_input_devices((PaDeviceIndex)j);
        }
        if (strstr(lpInfo->name, "Multus")) {
            if (lpInfo->maxOutputChannels >= 2) {
                if (lpInfo->hostApi == apiTypeMME) {
                    print_time();
                    fprintf(G_fp_logfile, "[%d] main. Proficio found: %s\n", line_number++, lpInfo->name);
                    playDevice = (PaDeviceIndex) j;
#ifndef RON

                    break;
#endif
                }
            }
        }
    }

    if (playDevice == 0) {
        print_time();
        fprintf(G_fp_logfile, "[%d] main. Mark II NOT FOUND (0).\n", line_number++);
        fflush(G_fp_logfile);
        Core_Send_Message("TRANSCEIVER I/Q AUDIO DEVICE NOT FOUND\nIS THE TRANSCEIVER ON?", 1);   /* trans 3.158 (as Pi) */
        MessageBoxA(NULL, "THE TRANSCEIVER I/Q AUDIO DEVICE HAS NOT BEEN FOUND \
							\r\nIs the Transceiver Powered ON? \
							\r\nHas the Transceiver been power cycled? \
							\r\nCheck the USB Connection \
							\r\nThen restart MSCC \r\n",
        					"SDRcore-trans", MB_OK | MB_ICONEXCLAMATION);
        goto error;
    }

    inputParameters.device = Pa_GetDefaultInputDevice(); /* default input device */
    if (inputParameters.device == paNoDevice) {
        print_time();
        fprintf(G_fp_logfile, "[%d] main. NO DEFAULT MICROPHONE DEVICE FOUND.\n", line_number++);
    }

    inputParameters.channelCount = inputchannels;
    inputParameters.sampleFormat = PA_SAMPLE_TYPE;
    inputParameters.suggestedLatency = 0.025f; // Pa_GetDeviceInfo(inputParameters.device)->defaultLowInputLatency;
    inputParameters.hostApiSpecificStreamInfo = NULL;

    outputParameters.device = playDevice;
    if (outputParameters.device == paNoDevice) {
        print_time();
        fprintf(G_fp_logfile, "[%d] main. Proficio Not found (2).\n", line_number++);
        MessageBoxA(NULL, "NO DEFAULT MICROPHONE DEVICE FOUND \r\n",
        					"SDRcore-trans", MB_OK | MB_ICONEXCLAMATION);
        goto error;
    }
    outputParameters.channelCount = 2;
    outputParameters.sampleFormat = PA_SAMPLE_TYPE;
    outputParameters.suggestedLatency = 0.025f; // Pa_GetDeviceInfo(outputParameters.device)->defaultLowOutputLatency;
    outputParameters.hostApiSpecificStreamInfo = NULL;

    /* trans 3.158 (as Pi): a missing digital mic falls back to the operator mic (mic_dev in
     * udp_thread.c); say so once. */
    if (G_digital_input_device_index == NO_INPUT_DEVICE && G_input_device_index != NO_INPUT_DEVICE) {
        print_time();
        fprintf(G_fp_logfile, "[%d] main. Digital mic not found - digital modes use the operator mic\n", line_number++);
        Core_Send_Message("DIGITAL MIC NOT FOUND (digital-microphone.ini)\nDIGITAL MODES WILL USE THE OPERATOR MIC", 0);
    }
    //Initialize the output devices structure
    //Now Start the audio stream
    if (G_input_device_index == NO_INPUT_DEVICE) {
        print_time();
        fprintf(G_fp_logfile, "[%d] main. No operator mic set: TX voice off\n", line_number++);
        Core_Send_Message("OPERATOR MIC NOT FOUND (operator-microphone.ini)\nVOICE TX WITH THE LOCAL MIC WILL NOT WORK", 0);   /* trans 3.158 (as Pi) */
        status = open_mic(0);
        if (status) {
            err = status;
            goto error;
        }
    } else {
        status = open_mic(0);                   /* without the mic when that does not open */
        if (g_open_failed) {
            print_time();
            fprintf(G_fp_logfile,
                "[%d] main. operator mic open failed (%d) — OUTPUT-ONLY I/Q (no mic)\n",
                line_number++, status);
            Core_Send_Message("OPERATOR MIC FAILED TO OPEN\nVOICE TX WITH THE LOCAL MIC WILL NOT WORK", 0);   /* trans 3.158 (as Pi) */
        }
        if (status) {
            err = status;
            goto error;
        }
    }
    /* A missing power_cal.ini stays missing. ms-sdr writes factory/power/<line>/
     * and the network INITIALIZE reloads it. Init_Power_All uses the built-in
     * table only until that reload. */
    Init_Power_All();
    remote_mic_init();
    while (G_all_threads_run) {
        Sleep(100);
        watch_mic();
    }
    remote_mic_shutdown();
    /* trans 3.158 (Ron 2026-11-10, same on the Pi): a normal stop just closes the stream and
     * exits 0. A close error is logged only; the "AUDIO START FAILED" error path is for
     * start-up failures.
     * 3.178 (Ron 2026-12-13): the stream was closed while running, without the stream lock, while
     * the CW carrier thread could still check / start it. With CW_CARRIER=1 that sometimes left
     * Ron's USB mic stuck at full scale after MSCC closed. Now: wait for the CW carrier and VOX
     * threads, then stop the stream, then close it, under the lock, each step logged. */
    pthread_join(p_CW_Carrier_thread, NULL);
    pthread_join(p_VOX_thread, NULL);
    print_time();
    fprintf(G_fp_logfile, "[%d] main. stop: CW carrier and VOX threads done\n", line_number++);
    pthread_mutex_lock(&g_stream_lock);
    if (stream != NULL) {
        if (Pa_IsStreamActive(stream) == 1) {
            err = Pa_StopStream(stream);
            print_time();
            fprintf(G_fp_logfile, "[%d] main. stop: Pa_StopStream %s\n", line_number++,
                err == paNoError ? "ok" : Pa_GetErrorText(err));
        }
        err = Pa_CloseStream(stream);
        print_time();
        fprintf(G_fp_logfile, "[%d] main. stop: Pa_CloseStream %s\n", line_number++,
            err == paNoError ? "ok" : Pa_GetErrorText(err));
        stream = NULL;
        fflush(G_fp_logfile);
    }
    pthread_mutex_unlock(&g_stream_lock);
    Sleep(100);
    Pa_Terminate();
    exit(0);

error:
    /* trans 3.158 (as Pi): fatal audio init. Log, tell the client (pop-up via ms-sdr), exit 1. */
    G_all_threads_run = 0;
    if (G_fp_logfile != NULL) {
        print_time();
        fprintf(G_fp_logfile, "[%d] An error occured while using the portaudio stream\n", line_number++);
        print_time();
        fprintf(G_fp_logfile, "[%d] Error number: %d\n", line_number++, err);
        print_time();
        fprintf(G_fp_logfile, "[%d] Error message: %s\n", line_number++,
            err != paNoError ? Pa_GetErrorText(err) : "(no PortAudio error - missing device)");
        print_time();
        fprintf(G_fp_logfile, "[%d] sdrcore-trans terminating (audio init failed)\n", line_number++);
        fflush(G_fp_logfile);
    }
    Core_Send_Message("AUDIO START FAILED, STOPPING\nSEE sdrcore-trans.log (MSCC-NET9 logs folder)", 1);
    MessageBoxA(NULL, "SDRcore-trans initialization FAILED.  Send logs to Multus SDR, LLC", "SDRcore-trans",
        MB_OK | MB_ICONEXCLAMATION);
    remote_mic_shutdown();
    Pa_Terminate();
    exit(1);
}

