// Automatic mic level for RADE transmit: a loudness leveler and a look-ahead peak limiter.
// Ported to C# from AgcStep.cpp in freedv-backend v2.0.0 (used by FreeDV 3.0.0),
// Copyright (c) 2026, Mooneer Salem. BSD 2-Clause: the full licence text is in
// FREEDV-BACKEND-LICENSE.txt, installed beside MSCC.Wpf.exe.
// The loudness measurement follows ITU-R BS.1770 (momentary, 400 ms, mono).

namespace MSCC.Wpf.RemoteAudio;

/// <summary>
/// RADE mic AGC (Ron 2026-12-23), off by default. Works on the 16 kHz voice just before the RADE encoder.
/// Leveler: moves the gain slowly (within 12 dB up or down) so the loudness going out settles on
/// -26 LUFS; it holds in pauses. Limiter: catches peaks at -1.5 dBFS, looking 4 ms ahead, so they are
/// turned down and not cut off. Audio thread only, except <see cref="Enabled"/> and the saved gain.
/// </summary>
internal sealed class RadeMicAgc
{
    // ---- Settings shared by every RADE session (V1 / V2 switch, restart) ----

    /// <summary>The AGC checkbox.</summary>
    public static bool Enabled { get => s_enabled; set => s_enabled = value; }
    private static volatile bool s_enabled;

    /// <summary>Leveler gain (dB) and controller sum (dB x s), kept for the next session.</summary>
    public static float SavedGainDb { get => s_gainDb; set => s_gainDb = Limit(value, GainLimitDb); }
    public static float SavedIntegral { get => s_integral; set => s_integral = Limit(value, GainLimitDb * IntegralSec); }
    private static volatile float s_gainDb;
    private static volatile float s_integral;

    private static float Limit(float v, float max) => float.IsFinite(v) ? Math.Clamp(v, -max, max) : 0f;

    // ---- FreeDV's values ----

    private const float TargetLufs = -26f;
    private const float GainLimitDb = 12f;
    private const float SmoothSec = 4f;
    private const float Kp = 0.5f;
    private const float IntegralSec = 4f;
    // More than 4 dB off for a while (2 s average): correct faster.
    private const float FastErrorDb = 4f;
    private const float FastAverageSec = 2f;
    private const float FastIntegralBoost = 4f;
    private const float FastSmoothSec = 1f;
    /// <summary>Mic loudness at or below this is a pause: the gain holds (FreeDV's value without noise suppression).</summary>
    private const float PauseLufs = -33f;
    private const float RampSec = 0.3f;
    private const float RampStartPeak = 0.1f;      // -20 dBFS

    private const float LimitDb = -1.5f;
    private const float LimitRatio = 20f;
    private const float KneeDb = 2f;
    private const float LookAheadSec = 0.004f;
    private const float ReleaseSec = 0.25f;
    private static readonly float KneeStart = MathF.Pow(10f, (LimitDb - KneeDb / 2f) / 20f);

    private const float NoReading = -100f;

    // ---- Leveler ----
    private readonly int _chunk;                   // 10 ms
    private readonly float _chunkSec;
    private int _inChunk;
    private float _chunkPeak;
    private float _errorAverage;
    private bool _rampStarted;
    private float _rampSec;
    private float _scale = 1f;
    private float _appliedDb;

    // ---- Loudness: K-weighting, then the mean of the last 400 ms ----
    private readonly double[] _b1 = new double[3], _a1 = new double[3], _b2 = new double[3], _a2 = new double[3];
    private double _x11, _x12, _y11, _y12, _x21, _x22, _y21, _y22;
    private readonly double[] _blocks = new double[40];
    private int _blockPos;
    private double _blockEnergy;
    private int _sinceReading;
    private float _loudness = NoReading;

    // ---- Limiter ----
    private readonly int _window;
    private readonly float[] _delay;
    private int _delayPos;
    private readonly float[] _holdValue;
    private readonly long[] _holdIndex;
    private int _holdHead, _holdCount;
    private long _index;
    private float _released = 1f;
    private readonly float _releaseAlpha;
    private readonly float[] _average;
    private double _averageSum;
    private int _averagePos;

    public RadeMicAgc(int rate)
    {
        _chunk = rate / 100;
        _chunkSec = (float)_chunk / rate;
        _window = Math.Max(2, (int)MathF.Round(rate * LookAheadSec));
        _delay = new float[_window - 1];
        _holdValue = new float[_window];
        _holdIndex = new long[_window];
        _average = new float[_window];
        _releaseAlpha = 1f - MathF.Exp(-1f / (rate * ReleaseSec));
        MakeKWeighting(rate);
        Reset();
    }

    /// <summary>Leveler gain now applied, dB.</summary>
    public float AppliedGainDb => _appliedDb;

    /// <summary>Start of an over: empty the limiter and the loudness window. The leveler gain is kept.</summary>
    public void Reset()
    {
        Array.Clear(_delay);
        _delayPos = 0;
        _holdHead = _holdCount = 0;
        _index = 0;
        _released = 1f;
        Array.Fill(_average, 1f);
        _averageSum = _window;
        _averagePos = 0;

        _inChunk = 0;
        _chunkPeak = 0f;
        _errorAverage = 0f;
        _x11 = _x12 = _y11 = _y12 = _x21 = _x22 = _y21 = _y22 = 0;
        Array.Clear(_blocks);
        _blockPos = 0;
        _blockEnergy = 0;
        _sinceReading = 0;
        _loudness = NoReading;
        _rampStarted = false;
        _rampSec = 0f;
        SetScale();
    }

    /// <summary>One voice sample in, one out (4 ms later). The input may be over full scale; the output never is.</summary>
    public float Process(float x)
    {
        float peak = MathF.Abs(x);
        if (peak > _chunkPeak) _chunkPeak = peak;

        float y = Limiter(x * _scale);
        AddLoudness(y);

        if (++_inChunk >= _chunk)
        {
            _inChunk = 0;
            EndChunk();
            _chunkPeak = 0f;
        }
        return y;
    }

    private void EndChunk()
    {
        _blocks[_blockPos] = _blockEnergy;
        _blockEnergy = 0;
        _blockPos = (_blockPos + 1) % _blocks.Length;
        if (++_sinceReading >= 5)
        {
            _sinceReading = 0;
            double sum = 0;
            foreach (double b in _blocks) sum += b;
            double mean = sum / (_blocks.Length * _chunk);
            _loudness = mean > 1e-9 ? (float)(-0.691 + 10.0 * Math.Log10(mean)) : NoReading;
        }

        float gain = s_gainDb;
        // The pause test is on the mic's own loudness: what goes out, less the gain.
        if (_loudness > NoReading + 1f && _loudness - gain > PauseLufs)
        {
            float error = TargetLufs - _loudness;
            _errorAverage += (error - _errorAverage) * MathF.Min(1f, _chunkSec / FastAverageSec);
            bool fast = MathF.Abs(_errorAverage) > FastErrorDb;

            SavedIntegral = s_integral + error * _chunkSec * (fast ? FastIntegralBoost : 1f);
            float want = Limit(Kp * error + s_integral / IntegralSec, GainLimitDb);
            SavedGainDb = gain + (want - gain) / (fast ? FastSmoothSec : SmoothSec) * _chunkSec;
        }

        // The kept gain comes in over 0.3 s of real voice, so the first syllable does not jump.
        if (!_rampStarted && _chunkPeak > RampStartPeak) _rampStarted = true;
        if (_rampStarted) _rampSec += _chunkSec;
        SetScale();
    }

    private void SetScale()
    {
        _appliedDb = s_gainDb * (_rampStarted ? MathF.Min(1f, _rampSec / RampSec) : 1f);
        _scale = MathF.Pow(10f, _appliedDb / 20f);
    }

    // ---- Limiter ----

    private float Limiter(float x)
    {
        float need = 1f;
        float a = MathF.Abs(x);
        if (a > KneeStart)
        {
            float db = 20f * MathF.Log10(a);
            need = MathF.Pow(10f, (KneeCurve(db) - db) / 20f);
        }

        float held = SlidingMinimum(need);
        if (held < _released) _released = held;
        else _released += (held - _released) * _releaseAlpha;

        // Averaged over the same 4 ms: a smooth way down that is complete when the peak comes out.
        _averageSum += _released - _average[_averagePos];
        _average[_averagePos] = _released;
        _averagePos = (_averagePos + 1) % _window;
        float gain = MathF.Min(1f, (float)(_averageSum / _window));

        float y = _delay[_delayPos] * gain;
        _delay[_delayPos] = x;
        _delayPos = (_delayPos + 1) % _delay.Length;
        return y;
    }

    private static float KneeCurve(float db)
    {
        float over = db - LimitDb;
        if (2f * over < -KneeDb) return db;
        if (2f * MathF.Abs(over) <= KneeDb)
        {
            float k = over + KneeDb / 2f;
            return db + (1f / LimitRatio - 1f) * (k * k) / (2f * KneeDb);
        }
        return LimitDb + over / LimitRatio;
    }

    /// <summary>Lowest of the last _window values.</summary>
    private float SlidingMinimum(float v)
    {
        if (_holdCount > 0 && _holdIndex[_holdHead] <= _index - _window)
        {
            _holdHead = (_holdHead + 1) % _window;
            _holdCount--;
        }
        while (_holdCount > 0)
        {
            int back = (_holdHead + _holdCount - 1) % _window;
            if (_holdValue[back] < v) break;
            _holdCount--;
        }
        int tail = (_holdHead + _holdCount) % _window;
        _holdValue[tail] = v;
        _holdIndex[tail] = _index++;
        _holdCount++;
        return _holdValue[_holdHead];
    }

    // ---- Loudness ----

    private void AddLoudness(float s)
    {
        double y1 = _b1[0] * s + _b1[1] * _x11 + _b1[2] * _x12 - _a1[1] * _y11 - _a1[2] * _y12;
        _x12 = _x11; _x11 = s; _y12 = _y11; _y11 = y1;
        double y2 = _b2[0] * y1 + _b2[1] * _x21 + _b2[2] * _x22 - _a2[1] * _y21 - _a2[2] * _y22;
        _x22 = _x21; _x21 = y1; _y22 = _y21; _y21 = y2;
        _blockEnergy += y2 * y2;
    }

    /// <summary>The two BS.1770 filters (treble shelf, low cut) worked out for this sample rate.</summary>
    private void MakeKWeighting(int rate)
    {
        double k = Math.Tan(Math.PI * 1681.974450955533 / rate);
        const double q1 = 0.7071752369554196;
        double vh = Math.Pow(10.0, 3.999843853973347 / 20.0);
        double vb = Math.Pow(vh, 0.4996667741545416);
        double a0 = 1.0 + k / q1 + k * k;
        _b1[0] = (vh + vb * k / q1 + k * k) / a0;
        _b1[1] = 2.0 * (k * k - vh) / a0;
        _b1[2] = (vh - vb * k / q1 + k * k) / a0;
        _a1[1] = 2.0 * (k * k - 1.0) / a0;
        _a1[2] = (1.0 - k / q1 + k * k) / a0;

        k = Math.Tan(Math.PI * 38.13547087602444 / rate);
        const double q2 = 0.5003270373238773;
        a0 = 1.0 + k / q2 + k * k;
        _b2[0] = 1.0; _b2[1] = -2.0; _b2[2] = 1.0;
        _a2[1] = 2.0 * (k * k - 1.0) / a0;
        _a2[2] = (1.0 - k / q2 + k * k) / a0;
    }
}
