using System.Runtime.InteropServices;

namespace MSCC.Wpf.RemoteAudio;

/// <summary>
/// RADE V2 (FreeDV radio autoencoder) through mscc_rade.dll (native/rade, built from freedv/rade_c).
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
}

/// <summary>Opens / closes the native RADE context and makes the two streams.</summary>
public sealed class RadeSession : IDisposable
{
    private RadeSession() { }

    public RadeTxStream Tx { get; private set; } = null!;
    public RadeRxStream Rx { get; private set; } = null!;

    /// <summary>Open RADE V2. Returns null (and the reason) if the DLLs are missing or open fails.</summary>
    public static RadeSession? Open(out string error)
    {
        error = "";
        try
        {
            if (RadeNative.mrade_open(1) != 0)
            {
                error = "mrade_open failed";
                return null;
            }
            int speechFrame = RadeNative.mrade_speech_frame();
            int txMax = RadeNative.mrade_tx_max();
            return new RadeSession
            {
                Tx = new RadeTxStream(speechFrame, txMax),
                Rx = new RadeRxStream(),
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
            if (sync != 0)
                return $"RADE V2: SYNC  SNR {snr:0} dB  {foff:+0;-0;0} Hz";
            // Mistune = signal seen but more than 31 Hz off (receiver only pulls +-31 Hz).
            // In USB, audio too high means the dial is too low.
            return mistune > 0 ? "RADE V2: no sync - signal too high, move the dial UP"
                 : mistune < 0 ? "RADE V2: no sync - signal too low, move the dial DOWN"
                 : "RADE V2: no sync";
        }
        catch
        {
            return "RADE V2: —";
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

    private readonly FirDecimator _down = new(3, 7200f / 48000f);
    private readonly FirInterpolator _up = new(6, 3600f / 48000f);
    private readonly short[] _speech;
    private int _speechCount;
    private readonly short[] _modem;
    private readonly SampleFifo _out = new(48000);
    private readonly float[] _upScratch = new float[6];

    internal RadeTxStream(int speechFrame, int txMax)
    {
        _speech = new short[Math.Max(1, speechFrame)];
        _modem = new short[Math.Max(1, txMax)];
    }

    private volatile bool _eooRequested;
    private volatile bool _resumeRequested;
    private bool _ended;

    /// <summary>End of over (UI thread): after the frame now queued, send the RADE end-of-over
    /// frame, then silence until <see cref="Resume"/>. The receiver drops sync at once.</summary>
    public void RequestEndOfOver() => _eooRequested = true;

    /// <summary>Start a new over (UI thread): key-down, or PTT clicked again during the end-of-over hold.</summary>
    public void Resume()
    {
        _eooRequested = false;
        _resumeRequested = true;
    }

    public short Process(short micSample)
    {
        if (_resumeRequested)
        {
            _resumeRequested = false;
            _ended = false;
            _speechCount = 0;
        }
        if (_eooRequested && !_ended)
        {
            _eooRequested = false;
            _ended = true;
            _speechCount = 0;
            int n = RadeNative.mrade_tx_eoo(_modem, _modem.Length);  /* also drops the partial frame */
            AppendModem(n);
        }

        if (_down.Push(micSample / 32768f, out float s16k) && !_ended)
        {
            _speech[_speechCount++] = ToShort(s16k);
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
            _up.Push(_modem[i] * (ModemGain / 32768f), _upScratch);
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
/// A 60 ms cushion is built before speech plays, and again after any gap.
/// Called from the playback thread only.
/// </summary>
public sealed class RadeRxStream
{
    private const int Cushion = 48000 * 60 / 1000;
    private readonly FirDecimator _down = new(6, 3600f / 48000f);
    private readonly FirInterpolator _up = new(3, 7200f / 48000f);
    private readonly short[] _modem = new short[4096];
    private int _modemCount;
    private int _nin;
    private readonly short[] _speech = new short[4096];
    private readonly SampleFifo _out = new(48000);
    private readonly float[] _upScratch = new float[3];
    private bool _playing;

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
                _modemCount = 0;
                _nin = 0;
                for (int i = 0; i < n; i++)
                {
                    _up.Push(_speech[i] / 32768f, _upScratch);
                    for (int k = 0; k < 3; k++)
                        _out.Write(ToShort(_upScratch[k]));
                }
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
