using System.Runtime.InteropServices;

namespace MSCC.Wpf.RemoteAudio;

/// <summary>
/// RADE V1 or V2 (FreeDV radio autoencoder; V1 added 2026-12-07) through mscc_rade.dll (native/rade, built from freedv/rade_c).
/// The library holds one RADE context; transmit and receive streams share it.
/// Both streams work per 48 kHz sample, one sample out for each sample in, so they drop
/// into the existing mic sender and phones player without changing their timing.
/// </summary>
internal static class RadeNative
{
    private const string Dll = "mscc_rade.dll";

    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] public static extern int mrade_open(int v2);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] public static extern void mrade_close();
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] public static extern int mrade_speech_frame();
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] public static extern int mrade_tx_max();
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] public static extern int mrade_tx(short[] speech, short[] output, int outMax);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] public static extern int mrade_tx_eoo(short[] output, int outMax);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] public static extern int mrade_rx_nin();
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] public static extern int mrade_rx(short[] input, int nIn, short[] output, int outMax);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)]
    public static extern void mrade_status(out int sync, out float snrDb, out float foffHz, out int mistune, out int eooCount);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Ansi)]
    public static extern void mrade_set_callsign(string call);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)]
    public static extern int mrade_heard(byte[] buf, int len);
}

/// <summary>Opens / closes the native RADE context and makes the two streams.</summary>
public sealed class RadeSession : IDisposable
{
    private RadeSession() { }

    public RadeTxStream Tx { get; private set; } = null!;
    public RadeRxStream Rx { get; private set; } = null!;

    /// <summary>True = RADE V1 (what freedv-gui 2.x sends), false = RADE V2. Not compatible on air.</summary>
    public bool V1 { get; private set; }

    /// <summary>"RADE V1" / "RADE V2" for logs and status.</summary>
    public string Name => V1 ? "RADE V1" : "RADE V2";

    /// <summary>Mode of the open session, for the static status calls.</summary>
    private static volatile string s_name = "RADE V2";

    /// <summary>Open RADE V1 or V2. Returns null (and the reason) if the DLLs are missing or open fails.</summary>
    public static RadeSession? Open(bool v1, out string error)
    {
        error = "";
        try
        {
            if (RadeNative.mrade_open(v1 ? 0 : 1) != 0)
            {
                error = "mrade_open failed";
                return null;
            }
            int speechFrame = RadeNative.mrade_speech_frame();
            int txMax = RadeNative.mrade_tx_max();
            s_name = v1 ? "RADE V1" : "RADE V2";
            return new RadeSession
            {
                V1 = v1,
                Tx = new RadeTxStream(speechFrame, txMax, v1 ? RadeTxStream.ModemGainV1 : RadeTxStream.ModemGain),
                // Speech comes out per modem frame: 40 ms (V2) or 120 ms (V1); cushion = frame + margin.
                Rx = new RadeRxStream(v1 ? 160 : 60, v1 ? "V1" : "V2"),
            };
        }
        catch (DllNotFoundException ex)
        {
            error = "mscc_rade.dll / librade.dll not found: " + ex.Message;
        }
        catch (EntryPointNotFoundException ex)
        {
            error = "mscc_rade.dll is the wrong version: " + ex.Message;
        }
        catch (BadImageFormatException ex)
        {
            error = "mscc_rade.dll could not load: " + ex.Message;
        }
        return null;
    }

    private static int s_heardCount;

    /// <summary>
    /// Our callsign, freedv-gui format (A-Z 0-9 /). "" = none. Kept by the DLL across open / close.
    /// V1 (2026-12-07): sent in the end-of-over frame (first 8 characters).
    /// V2 (2026-12-07): streamed through each over, up to 32 characters (about 4.5 s per 8).
    /// </summary>
    public static void SetCallsign(string call)
    {
        try { RadeNative.mrade_set_callsign((call ?? "").Trim().ToUpperInvariant()); }
        catch { /* old / missing DLL: no callsign */ }
    }

    /// <summary>
    /// A callsign newly decoded from another station (checksum good): V1 from its end of over,
    /// V2 from the text streamed during its over. Null if none. Poll from one place (the UI timer).
    /// </summary>
    public static string? PollHeard()
    {
        try
        {
            var buf = new byte[40];
            int count = RadeNative.mrade_heard(buf, buf.Length);
            if (count == s_heardCount) return null;
            bool reopened = count < s_heardCount;   // counter restarts at each open
            s_heardCount = count;
            if (reopened && count == 0) return null;
            int n = Array.IndexOf(buf, (byte)0);
            string call = System.Text.Encoding.ASCII.GetString(buf, 0, n < 0 ? buf.Length : n).Trim();
            if (call.Length == 0) return null;
            return call;
        }
        catch
        {
            return null;
        }
    }

    /// <summary>Receive sync + SNR for FreeDV Reporter. False if the DLL can't answer.</summary>
    public static bool TryGetRx(out bool sync, out float snrDb)
    {
        try
        {
            RadeNative.mrade_status(out int s, out snrDb, out _, out _, out _);
            sync = s != 0;
            return true;
        }
        catch
        {
            sync = false; snrDb = 0;
            return false;
        }
    }

    /// <summary>Receive state for the window: "SYNC  SNR 12 dB  +3 Hz", "no sync", tuning hint.</summary>
    public static string Status()
    {
        try
        {
            RadeNative.mrade_status(out int sync, out float snr, out float foff, out int mistune, out _);
            string name = s_name;
            if (sync != 0)
                return $"{name}: SYNC  SNR {snr:0} dB  {foff:+0;-0;0} Hz";
            // Mistune = signal seen but more than 31 Hz off (receiver only pulls +-31 Hz).
            // In USB, audio too high means the dial is too low.
            // V1 has no mistune indicator (always 0).
            return mistune > 0 ? $"{name}: no sync - signal too high, move the dial UP"
                 : mistune < 0 ? $"{name}: no sync - signal too low, move the dial DOWN"
                 : $"{name}: no sync";
        }
        catch
        {
            return s_name + ": —";
        }
    }

    public void Dispose()
    {
        try { RadeNative.mrade_close(); } catch { /* DLL gone: nothing open */ }
    }
}

/// <summary>
/// Transmit: operator speech at 48 kHz in, RADE modem audio at 48 kHz out (USB, ~1.0-1.9 kHz).
/// 48k -> 16k (decimate 3) -> 10 ms speech blocks -> mrade_tx -> 8 kHz modem frames
/// -> 48k (interpolate 6). Output waits for the first modem frame (about 40 ms + filters).
/// Called from the capture thread only.
/// </summary>
public sealed class RadeTxStream
{
    /// <summary>
    /// Fixed RADE signal level to the server (Ron 2026-12-06: Mic vol must not set power).
    /// rade_c gives ~-12 dBFS RMS; x1.8 puts it at ~-7 dBFS RMS, peaks near full scale,
    /// so the server ALC (Digital ceiling = power slider) holds the level.
    /// 2026-12-06 (Ron: no ALC action on digital): 1.8 read ALC 25 (~5 dB gain reduction;
    /// trans Remote Digital gain is fixed 2.5 x 1.3). 0.9 = -6 dB: peaks just under the
    /// ALC limit, ALC idle, power about 1 dB under the SSB power setting.
    /// </summary>
    public const float ModemGain = 0.9f;

    /// <summary>RADE V1 level (2026-12-07): at 0.9 V1 peaked 1.5 dB above V2 (-5.3 vs -6.8 dBFS),
    /// so 0.75 puts V1 peaks level with V2 (ALC idle) and RMS within 1 dB.</summary>
    public const float ModemGainV1 = 0.75f;

    private readonly float _gain;

    /// <summary>RADE power cut in dB, 0 to -10 (Ron 2026-12-10: at full SSB power RADE ran within 1 dB
    /// of the PA ceiling and was reported as driven too hard). Measured on the meter at SSB 100: the Pi's ALC rides RADE peaks down to
    /// a cut of about -5 dB, so 0 to -4 dB barely changes the power; from -6 dB on the ALC reads zero and the
    /// cut sets the RF level directly (-6 dB: 68 W peak / 45 W average). Set from the RX/TX tab.</summary>
    public static float CutDb
    {
        get => s_cutDb;
        set { s_cutDb = Math.Clamp(value, -10f, 0f); s_cutLin = MathF.Pow(10f, s_cutDb / 20f); }
    }
    private static volatile float s_cutDb = -6f;
    private static volatile float s_cutLin = MathF.Pow(10f, -6f / 20f);

    /// <summary>RADE mic TX EQ (Ron 2026-12-15): Low shelf 120 Hz, Mid peak 2 kHz, High shelf 5 kHz,
    /// on the 48 kHz mic after Mic vol, before the meter, VOX, recording and encoder. Static so it
    /// survives a RADE reopen (V1/V2 switch); set from the Remote window and at start.</summary>
    public static readonly PlaybackEq MicEq = new();

    public static void ApplyMicEq(bool on, float lowDb, float midDb, float highDb)
    {
        MicEq.SetSampleRate(48000);
        MicEq.ApplySettings(on, lowDb, midDb, highDb);
    }

    /// <summary>Mic AGC (Ron 2026-12-23), 16 kHz, last step before the encoder; the MIC bar and VOX stay before it.</summary>
    private readonly RadeMicAgc _agc = new(16000);
    private bool _agcWasOn;

    private readonly FirDecimator _down = new(3, 7200f / 48000f);
    private readonly FirInterpolator _up = new(6, 3600f / 48000f);
    private readonly short[] _speech;
    private int _speechCount;
    private readonly short[] _modem;
    private readonly SampleFifo _out = new(48000);
    private readonly float[] _upScratch = new float[6];

    internal RadeTxStream(int speechFrame, int txMax, float gain)
    {
        _gain = gain;
        _speech = new short[Math.Max(1, speechFrame)];
        _modem = new short[Math.Max(1, txMax)];
    }

    private volatile bool _eooRequested;
    private volatile bool _resumeRequested;
    private volatile bool _stopRequested;
    // True = the encoder rests. It must rest in receive: every transmitted V2 frame restarts the
    // receive side's callsign decode in mscc_rade.dll. Until 12.22.2 this started false, so no V2
    // callsign was decoded from RADE on to the end of the first over (Ron 2026-12-22).
    private bool _ended = true;

    /// <summary>End of over (UI thread): after the frame now queued, send the RADE end-of-over
    /// frame, then silence until <see cref="Resume"/>. The receiver drops sync at once.</summary>
    public void RequestEndOfOver() => _eooRequested = true;

    /// <summary>Start a new over (UI thread): key-down, or PTT clicked again during the end-of-over hold.</summary>
    public void Resume()
    {
        _eooRequested = false;
        _stopRequested = false;
        _resumeRequested = true;
    }

    /// <summary>Unkeyed (UI thread): rest the encoder, for unkeys without an end-of-over frame
    /// (SWR fault, CAT). Does nothing after a normal end of over.</summary>
    public void Stop() => _stopRequested = true;

    // ---- Mic check (Ron 2026-12-08, on-air report "a bit raspy"): peak and clipped samples of the
    // voice going into the encoder, per over, and a 16 kHz WAV of each over (the encoder's own input)
    // in %LOCALAPPDATA%\MSCC-NET9\rade-tx (newest 10 kept). Watching only: the signal is not changed.

    /// <summary>A mic sample at or above this (absolute) counts as clipped.</summary>
    private const int ClipLevel = 32700;
    private const int RecMaxSamples = 16000 * 120;   /* 2 minutes per over */
    private const int RecKeep = 10;

    private readonly short[] _rec = new short[RecMaxSamples];
    private int _recCount;
    private bool _inOver;
    private int _overPeak;
    private int _overClips;
    private long _overSamples;
    private volatile string _lastSaved = "";

    /// <summary>Folder for the per-over encoder input recordings.</summary>
    public static string RecordFolder { get; internal set; } =
        System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "MSCC-NET9", "rade-tx");

    /// <summary>Record tick box beside AGC (Ron 2026-12-31): save each over sent. On unless turned off.</summary>
    public static volatile bool RecordEnabled = true;

    // Live window (Ron 2026-12-08: real time): peak + clips since the window last polled (~0.5 s).
    private int _livePeak;
    private int _liveClips;
    private int _barPeak;

    /// <summary>True while an over is being sent (key-down to end of over).</summary>
    public bool InOver => _inOver;

    /// <summary>Peak mic sample since the last call (the level bar polls every 50 ms).</summary>
    public int PollBarPeak() => Interlocked.Exchange(ref _barPeak, 0);

    // RADE VOX (Ron 2026-12-13, WPF 12.13.7): the mic feeds the encoder in receive too, so VOX
    // listens here (after Mic vol), in and out of an over.
    private int _voxPeak;

    /// <summary>Peak mic sample since the last call, always (client VOX for RADE polls every 50 ms).</summary>
    public int PollVoxPeak() => Interlocked.Exchange(ref _voxPeak, 0);

    /// <summary>
    /// Real-time mic line, polled by the Remote window (~every 0.5 s; each poll starts a new window).
    /// Transmitting: "MIC: peak 0.40 (-8 dB)" (FreeDV-style 0..1 and dB), or "MIC: Clipping N" (samples cut in this window).
    /// Not transmitting: "MIC: -".
    /// </summary>
    public string PollMicLine(out bool clipped)
    {
        int peak = Interlocked.Exchange(ref _livePeak, 0);
        int clips = Interlocked.Exchange(ref _liveClips, 0);
        clipped = false;
        if (!_inOver) return "MIC: -";
        if (clips > 0) { clipped = true; return $"MIC: Clipping {clips}"; }
        return peak > 0 ? $"MIC: peak {peak / 32768.0:0.00} ({20 * Math.Log10(peak / 32768.0):0} dB)" : "MIC: silent";
    }

    private void StartOverCheck()
    {
        _recCount = 0;
        Volatile.Write(ref _overPeak, 0);
        Volatile.Write(ref _overClips, 0);
        Interlocked.Exchange(ref _overSamples, 0);
        _inOver = true;
    }

    private void EndOverCheck()
    {
        if (!_inOver) return;
        _inOver = false;
        if (!RecordEnabled) return;
        if (_recCount < 1600) return;   /* under 0.1 s: nothing worth keeping */
        var copy = new short[_recCount];
        Array.Copy(_rec, copy, _recCount);
        string name = $"rade-tx-{DateTime.Now:yyyyMMdd-HHmmss}.wav";
        _lastSaved = name;
        Task.Run(() => SaveWav(name, copy));
    }

    private static void SaveWav(string name, short[] pcm)
    {
        try
        {
            string dir = RecordFolder;
            System.IO.Directory.CreateDirectory(dir);
            using (var fs = new System.IO.FileStream(System.IO.Path.Combine(dir, name), System.IO.FileMode.Create))
            using (var w = new System.IO.BinaryWriter(fs))
            {
                int bytes = pcm.Length * 2;
                w.Write("RIFF"u8); w.Write(36 + bytes); w.Write("WAVE"u8);
                w.Write("fmt "u8); w.Write(16); w.Write((short)1); w.Write((short)1);
                w.Write(16000); w.Write(32000); w.Write((short)2); w.Write((short)16);
                w.Write("data"u8); w.Write(bytes);
                foreach (short v in pcm) w.Write(v);
            }
            var old = new System.IO.DirectoryInfo(dir).GetFiles("rade-tx-*.wav")
                .OrderByDescending(f => f.Name).Skip(RecKeep);
            foreach (var f in old) { try { f.Delete(); } catch { } }
        }
        catch { /* a failed recording must never touch transmit */ }
    }

    public short Process(short micSample)
    {
        float voice = MicEq.Process(micSample / 32768f);   /* bypassed when off or flat */
        micSample = (short)Math.Clamp(MathF.Round(voice * 32768f), -32768f, 32767f);
        bool agc = RadeMicAgc.Enabled;
        if (!agc) voice = micSample / 32768f;   /* AGC on: a Mic EQ boost reaches the limiter uncut */
        if (_resumeRequested)
        {
            _resumeRequested = false;
            _ended = false;
            _speechCount = 0;
            _agcWasOn = false;   /* new over: fresh limiter, same gain */
            StartOverCheck();
        }
        if (_eooRequested && !_ended)
        {
            _eooRequested = false;
            _ended = true;
            _speechCount = 0;
            EndOverCheck();
            int n = RadeNative.mrade_tx_eoo(_modem, _modem.Length);  /* also drops the partial frame */
            AppendModem(n);
        }
        if (_stopRequested)
        {
            _stopRequested = false;
            if (!_ended)
            {
                _ended = true;
                _speechCount = 0;
                EndOverCheck();
            }
        }

        {
            int v = micSample < 0 ? -micSample : micSample;
            if (v > _voxPeak) Volatile.Write(ref _voxPeak, v);
        }

        if (_inOver)
        {
            int a = micSample < 0 ? -micSample : micSample;
            if (a > _overPeak) Volatile.Write(ref _overPeak, a);
            if (a >= ClipLevel) Interlocked.Increment(ref _overClips);
            Interlocked.Increment(ref _overSamples);
            if (a > _livePeak) Volatile.Write(ref _livePeak, a);
            if (a > _barPeak) Volatile.Write(ref _barPeak, a);
            if (a >= ClipLevel) Interlocked.Increment(ref _liveClips);
        }

        if (_down.Push(voice, out float s16k) && !_ended)
        {
            if (agc)
            {
                if (!_agcWasOn) _agc.Reset();
                s16k = _agc.Process(s16k);
            }
            _agcWasOn = agc;
            short enc = ToShort(s16k);
            _speech[_speechCount++] = enc;
            if (_inOver && _recCount < _rec.Length) _rec[_recCount++] = enc;
            if (_speechCount >= _speech.Length)
            {
                _speechCount = 0;
                AppendModem(RadeNative.mrade_tx(_speech, _modem, _modem.Length));
            }
        }
        return _out.TryRead(out short y) ? y : (short)0;
    }

    private void AppendModem(int n)
    {
        for (int i = 0; i < n; i++)
        {
            _up.Push(_modem[i] * (_gain * s_cutLin / 32768f), _upScratch);
            for (int k = 0; k < 6; k++)
                _out.Write(ToShort(_upScratch[k]));
        }
    }

    private static short ToShort(float x)
    {
        int v = (int)MathF.Round(x * 32768f);
        return (short)Math.Clamp(v, short.MinValue, short.MaxValue);
    }
}

/// <summary>
/// Receive: radio audio at 48 kHz in, decoded speech at 48 kHz out (silence when not in sync).
/// 48k -> 8k (decimate 6) -> mrade_rx in rade_nin() blocks -> 16 kHz speech -> 48k (interpolate 3).
/// A cushion (60 ms V2, 160 ms V1) is built before speech plays, and again after any gap.
/// Called from the playback thread only.
/// </summary>
public sealed class RadeRxStream
{
    private readonly int Cushion;

    /// <summary>Saves received overs while Record is ticked (Ron 2026-12-31).</summary>
    internal readonly RadeRxRecorder Recorder;

    internal RadeRxStream(int cushionMs, string mode)
    {
        Cushion = 48000 * cushionMs / 1000;
        Recorder = new RadeRxRecorder(mode);
    }
    private readonly FirDecimator _down = new(6, 3600f / 48000f);
    private readonly FirInterpolator _up = new(3, 7200f / 48000f);
    private readonly short[] _modem = new short[4096];
    private int _modemCount;
    private int _nin;
    private readonly short[] _speech = new short[4096];
    private readonly SampleFifo _out = new(48000);
    private readonly float[] _upScratch = new float[3];
    private bool _playing;
    private readonly SpeechLeveler _level = new(16000);   // Ron 2026-12-09: RADE receive too quiet at volume 100

    // Sync statistics (Ron 2026-12-07), counted in 8 kHz modem samples on the playback thread.
    private const int ModemRate = 8000;
    private const int RealSyncSamples = ModemRate;   // a sync of 1 s or more counts; shorter = "short"
    private readonly object _statsLock = new();
    private bool _inSync;
    private long _curSamples, _longestSamples, _totalSamples;
    private int _syncs, _shortSyncs;
    private volatile bool _resetStats;

    /// <summary>Clear the sync counters (UI thread); done on the playback thread at the next frame.</summary>
    public void ResetSyncStats() => _resetStats = true;

    /// <summary>Sync counters since RADE opened or the last reset.</summary>
    public RadeSyncStats GetSyncStats()
    {
        lock (_statsLock)
            return new RadeSyncStats(_syncs, _shortSyncs,
                _longestSamples / (double)ModemRate,
                _inSync ? _curSamples / (double)ModemRate : 0,
                _totalSamples / (double)ModemRate, _inSync);
    }

    // One log line per received over (2026-12-22). The count here is separate from PollHeard's.
    private readonly RadeOverLog _overLog = new();
    private readonly byte[] _callBuf = new byte[40];
    private int _callCount = -1;

    /// <summary>Next finished over for the log. False if there is none.</summary>
    public bool TryReadOver(out string line) => _overLog.TryRead(out line) || Recorder.TryReadLine(out line);

    private string? NewCall()
    {
        int count = RadeNative.mrade_heard(_callBuf, _callBuf.Length);
        bool isNew = _callCount >= 0 && count != _callCount;
        _callCount = count;
        if (!isNew) return null;
        int n = Array.IndexOf(_callBuf, (byte)0);
        return System.Text.Encoding.ASCII.GetString(_callBuf, 0, n < 0 ? _callBuf.Length : n).Trim();
    }

    private bool CountSync(int modemSamples)
    {
        RadeNative.mrade_status(out int sync, out float snr, out _, out _, out _);
        _overLog.Push(sync != 0, snr, modemSamples, NewCall());
        lock (_statsLock)
        {
            if (_resetStats)
            {
                _resetStats = false;
                _syncs = _shortSyncs = 0;
                _longestSamples = _totalSamples = 0;
                _curSamples = 0;   // a sync now running restarts from here
            }
            if (sync != 0)
            {
                if (!_inSync) { _inSync = true; _curSamples = 0; }
                long before = _curSamples;
                _curSamples += modemSamples;
                _totalSamples += modemSamples;
                if (before < RealSyncSamples && _curSamples >= RealSyncSamples) _syncs++;
                if (_curSamples > _longestSamples && _curSamples >= RealSyncSamples) _longestSamples = _curSamples;
            }
            else if (_inSync)
            {
                _inSync = false;
                if (_curSamples < RealSyncSamples) _shortSyncs++;
                _curSamples = 0;
            }
        }
        return sync != 0;
    }

    public short Process(short radioSample)
    {
        if (_down.Push(radioSample / 32768f, out float s8k))
        {
            if (_nin <= 0)
                _nin = Math.Min(RadeNative.mrade_rx_nin(), _modem.Length);
            _modem[_modemCount++] = ToShort(s8k);
            if (_modemCount >= _nin && _nin > 0)
            {
                int n = RadeNative.mrade_rx(_modem, _modemCount, _speech, _speech.Length);
                bool sync = CountSync(_modemCount);
                for (int i = 0; i < n; i++)
                {
                    float voice = _level.Process(_speech[i] / 32768f);
                    _up.Push(voice, _upScratch);
                    for (int k = 0; k < 3; k++)
                        _out.Write(ToShort(_upScratch[k]));
                    _speech[i] = ToShort(voice);   // for the recording only
                }
                Recorder.Frame(_overLog.InOver, sync, _overLog.Calls, _modem, _modemCount, _speech, n);
                _modemCount = 0;
                _nin = 0;
            }
        }

        if (!_playing)
        {
            if (_out.Count < Cushion)
                return 0;
            _playing = true;
        }
        if (_out.TryRead(out short y))
            return y;
        _playing = false;
        return 0;
    }

    private static short ToShort(float x)
    {
        int v = (int)MathF.Round(x * 32768f);
        return (short)Math.Clamp(v, short.MinValue, short.MaxValue);
    }
}

/// <summary>
/// Automatic level for decoded RADE speech (Ron 2026-12-09: volume 100 still quieter than other apps).
/// The decoder gives the other station's mic level (often about -25 dBFS RMS); this brings speech
/// to about -18 dBFS RMS, between 0.5x and 10x (-6..+20 dB). The gain rises slowly (6 dB/s) and
/// falls quickly (30 dB/s); in pauses (level under -45 dBFS) it holds, so silence is not pumped up.
/// A soft limiter above 0.7 keeps peaks under full scale. One instance per stream, one thread.
/// </summary>
internal sealed class SpeechLeveler
{
    private const float TargetRms = 0.126f;      // -18 dBFS
    private const float GateRms = 0.0056f;       // -45 dBFS: below this, hold the gain
    private const float MinGain = 0.5f, MaxGain = 10f;
    private const float Knee = 0.7f;
    private readonly float _msAlpha, _up, _down;
    private float _ms, _gain = 2f;

    public SpeechLeveler(int rate)
    {
        _msAlpha = 1f - MathF.Exp(-1f / (0.3f * rate));    // 300 ms power average
        _up = MathF.Pow(10f, 6f / 20f / rate);              // +6 dB per second
        _down = MathF.Pow(10f, -30f / 20f / rate);          // -30 dB per second
    }

    public float Gain => _gain;

    public float Process(float x)
    {
        _ms += _msAlpha * (x * x - _ms);
        float rms = MathF.Sqrt(_ms);
        if (rms > GateRms)
        {
            float want = Math.Clamp(TargetRms / rms, MinGain, MaxGain);
            if (want > _gain) _gain = MathF.Min(_gain * _up, want);
            else if (want < _gain) _gain = MathF.Max(_gain * _down, want);
        }
        float y = x * _gain;
        float a = MathF.Abs(y);
        if (a > Knee)
        {
            float room = 0.99f - Knee;
            y = MathF.CopySign(Knee + room * MathF.Tanh((a - Knee) / room), y);
        }
        return y;
    }
}

/// <summary>RADE receive sync counters: syncs of 1 s or more, shorter ones, longest / current / total seconds.</summary>
public readonly record struct RadeSyncStats(int Syncs, int ShortSyncs, double LongestSec, double CurrentSec, double TotalSec, bool InSync)
{
    public static string Time(double s) => s < 60 ? $"{s:0.0} s" : $"{(int)(s / 60)} m {(int)s % 60:00} s";

    /// <summary>"Syncs 14 (+6 short)  ·  longest 23.6 s  ·  now 4.2 s  ·  total 1 m 52 s"</summary>
    public override string ToString() =>
        $"Syncs {Syncs}{(ShortSyncs > 0 ? $" (+{ShortSyncs} short)" : "")}  ·  longest {Time(LongestSec)}" +
        (InSync ? $"  ·  now {Time(CurrentSec)}" : "") + $"  ·  total {Time(TotalSec)}";
}

/// <summary>Single-thread ring of int16 samples. Overflow drops the oldest.</summary>
internal sealed class SampleFifo
{
    private readonly short[] _buf;
    private int _read, _write;

    public SampleFifo(int capacity) => _buf = new short[capacity];

    public int Count { get; private set; }

    public void Write(short s)
    {
        if (Count == _buf.Length)
        {
            _read = (_read + 1) % _buf.Length;
            Count--;
        }
        _buf[_write] = s;
        _write = (_write + 1) % _buf.Length;
        Count++;
    }

    public bool TryRead(out short s)
    {
        if (Count == 0)
        {
            s = 0;
            return false;
        }
        s = _buf[_read];
        _read = (_read + 1) % _buf.Length;
        Count--;
        return true;
    }
}

/// <summary>Windowed-sinc low-pass taps (Blackman), unity gain at DC.</summary>
internal static class FirDesign
{
    public static float[] LowPass(int taps, float cutoffNormalized)
    {
        var h = new float[taps];
        double m = taps - 1;
        double sum = 0;
        for (int i = 0; i < taps; i++)
        {
            double x = i - m / 2.0;
            double sinc = Math.Abs(x) < 1e-9 ? 2 * cutoffNormalized
                : Math.Sin(2 * Math.PI * cutoffNormalized * x) / (Math.PI * x);
            double w = 0.42 - 0.5 * Math.Cos(2 * Math.PI * i / m) + 0.08 * Math.Cos(4 * Math.PI * i / m);
            h[i] = (float)(sinc * w);
            sum += h[i];
        }
        for (int i = 0; i < taps; i++)
            h[i] = (float)(h[i] / sum);
        return h;
    }
}

/// <summary>Low-pass then keep every Nth sample. cutoff is a fraction of the input rate.</summary>
internal sealed class FirDecimator
{
    private readonly int _factor;
    private readonly float[] _h;
    private readonly float[] _hist;
    private int _pos, _phase;

    public FirDecimator(int factor, float cutoff)
    {
        _factor = factor;
        _h = FirDesign.LowPass(factor * 24 + 1, cutoff);
        _hist = new float[_h.Length];
    }

    public bool Push(float x, out float y)
    {
        _hist[_pos] = x;
        _pos = (_pos + 1) % _hist.Length;
        if (++_phase < _factor)
        {
            y = 0;
            return false;
        }
        _phase = 0;
        float acc = 0;
        int idx = _pos;
        for (int k = _h.Length - 1; k >= 0; k--)
        {
            acc += _h[k] * _hist[idx];
            idx = (idx + 1) % _hist.Length;
        }
        y = acc;
        return true;
    }
}

/// <summary>Insert zeros, low-pass, gain N: one sample in, N out. cutoff is a fraction of the output rate.</summary>
internal sealed class FirInterpolator
{
    private readonly int _factor;
    private readonly float[] _h;
    private readonly float[] _hist;
    private int _pos;

    public FirInterpolator(int factor, float cutoff)
    {
        _factor = factor;
        _h = FirDesign.LowPass(factor * 24 + 1, cutoff);
        for (int i = 0; i < _h.Length; i++)
            _h[i] *= factor;
        _hist = new float[_h.Length];
    }

    public void Push(float x, float[] output)
    {
        for (int p = 0; p < _factor; p++)
        {
            _hist[_pos] = p == 0 ? x : 0f;
            _pos = (_pos + 1) % _hist.Length;
            float acc = 0;
            int idx = _pos;
            for (int k = _h.Length - 1; k >= 0; k--)
            {
                acc += _h[k] * _hist[idx];
                idx = (idx + 1) % _hist.Length;
            }
            output[p] = acc;
        }
    }
}
