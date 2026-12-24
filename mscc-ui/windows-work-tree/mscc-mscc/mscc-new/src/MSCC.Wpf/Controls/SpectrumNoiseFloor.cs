using System;

namespace MSCC.Wpf.Controls;

/// <summary>
/// S/W BASELINE AUTO: follows the noise floor of the spectrum (display dBm).
/// One frame is measured as its 30th percentile, so signals hardly count, also on a busy band.
/// Small changes are followed slowly. A change of more than <see cref="JumpDb"/> dB that lasts
/// (new band, attenuator, antenna) is taken over quickly; a static crash is over before that.
/// </summary>
public sealed class SpectrumNoiseFloor
{
    public const float Percentile = 0.30f;
    public const double SlowSec = 4.0;
    public const float JumpDb = 4f;
    public const double JumpWaitSec = 0.4;
    public const double FastSec = 0.15;
    public const float JumpDoneDb = 0.5f;
    /// <summary>Below this there is no receiver behind the data (server floor is -163.6 at centre cal).</summary>
    public const float NoSignalDb = -160f;
    /// <summary>No measuring for this long after transmit: the server averages the spectrum.</summary>
    public const double AfterTxSec = 1.0;

    private float[] _work = Array.Empty<float>();
    private double _farSec;
    private int _farSign;
    private double _holdSec;
    private bool _jumping;

    /// <summary>Noise floor in dBm, null until the first receive frame.</summary>
    public float? FloorDb { get; private set; }

    /// <summary>One spectrum frame. <paramref name="offsetDb"/> = raw to display dBm (dB CAL).</summary>
    public void Add(float[] data, float offsetDb, double seconds, bool transmitting)
    {
        seconds = Math.Clamp(seconds, 0.0, 0.5);
        if (transmitting)
        {
            _holdSec = AfterTxSec;
            _farSec = 0;
            _jumping = false;
            return;
        }
        if (_holdSec > 0)
        {
            _holdSec -= seconds;
            return;
        }
        if (data.Length < 100) return;

        float now = Measure(data) + offsetDb;
        if (float.IsNaN(now) || now < NoSignalDb) return;
        if (FloorDb is not float floor)
        {
            FloorDb = now;
            return;
        }

        float diff = now - floor;
        int sign = Math.Abs(diff) > JumpDb ? Math.Sign(diff) : 0;
        _farSec = sign != 0 && sign == _farSign ? _farSec + seconds : 0;
        _farSign = sign;

        // A big difference waits first: either it lasts (then fast, all the way) or it was a crash
        // (then not at all).
        if (_farSec >= JumpWaitSec) _jumping = true;
        else if (sign != 0 && !_jumping) return;
        if (Math.Abs(diff) < JumpDoneDb) _jumping = false;
        double tau = _jumping ? FastSec : SlowSec;
        FloorDb = floor + diff * (float)(1.0 - Math.Exp(-seconds / tau));
    }

    private float Measure(float[] data)
    {
        if (_work.Length != data.Length) _work = new float[data.Length];
        Array.Copy(data, _work, data.Length);
        Array.Sort(_work);
        return _work[(int)(Percentile * (_work.Length - 1))];
    }

    /// <summary>Share of the spectrum height below the noise floor for a slider value (100 = at the bottom).</summary>
    public static float HeightToShare(int height) => 0.5f * (1f - Math.Clamp(height, 0, 100) / 100f);

    /// <summary>Slider value that puts the floor where it is in the given window.</summary>
    public static int HeightFor(float floorDb, float minDb, float maxDb)
    {
        float share = (floorDb - minDb) / Math.Max(1f, maxDb - minDb);
        return Math.Clamp((int)Math.Round(100f * (1f - share / 0.5f)), 0, 100);
    }

    /// <summary>
    /// dBm window with the floor at the wanted height. The top stays at GRID MAX; it moves up only
    /// when the band is so noisy that less than 40 dB would be left.
    /// </summary>
    public static void Window(float floorDb, int height, float gridMaxDb, out float minDb, out float maxDb)
    {
        float share = HeightToShare(height);
        maxDb = gridMaxDb;
        minDb = (floorDb - share * maxDb) / (1f - share);
        if (maxDb - minDb < 40f)
        {
            minDb = floorDb - share * 40f;
            maxDb = minDb + 40f;
        }
    }
}
