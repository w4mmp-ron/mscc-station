using MSCC.Wpf.RemoteAudio;
using Xunit;

namespace MSCC.Tests;

/// <summary>
/// RADE V1 and V2 through the client's own code: speech-like audio -> encoder -> modem audio -> I/Q ->
/// (noise) -> USB demodulated -> decoder. Nothing is keyed; no sound device is used.
/// RequestEndOfOver / Stop are not called after Resume: they save a recording in the user's folder.
/// </summary>
public class RadeTests
{
    private const int Rate = 48000;

    /// <summary>Voice-like: 120 Hz pitch with harmonics shaped by moving formants, in syllables.</summary>
    internal static short Voice(int i)
    {
        double t = (double)i / Rate, v = 0;
        double f0 = 120 + 15 * Math.Sin(2 * Math.PI * 0.7 * t);
        double f1 = 500 + 200 * Math.Sin(2 * Math.PI * 1.3 * t), f2 = 1500 + 500 * Math.Sin(2 * Math.PI * 0.9 * t);
        for (int h = 1; h <= 25; h++)
        {
            double f = f0 * h, a = Math.Exp(-Math.Pow((f - f1) / 180, 2)) + 0.5 * Math.Exp(-Math.Pow((f - f2) / 250, 2)) + 0.02;
            v += a * Math.Sin(2 * Math.PI * h * (120 * t - 15 / (2 * Math.PI * 0.7) * Math.Cos(2 * Math.PI * 0.7 * t)));
        }
        double syllable = 0.5 + 0.5 * Math.Sin(2 * Math.PI * 4 * t);
        return (short)(v * syllable * 6000);
    }

    private static (double syncSeconds, double speechRms, float snr) RoundTrip(bool v1, double noise, bool signal = true)
    {
        using var rade = RadeSession.Open(v1, out string error);
        Assert.True(rade != null, error);
        if (signal) rade!.Tx.Resume();   // key-down: the encoder rests until then
        var rnd = new Random(1);
        int n = Rate * 8;
        double speech = 0; int count = 0; float snr = 0;
        for (int i = 0; i < n; i++)
        {
            double modem = signal ? rade!.Tx.Process(Voice(i)) : 0;
            double g = Math.Sqrt(-2 * Math.Log(1 - rnd.NextDouble())) * Math.Cos(2 * Math.PI * rnd.NextDouble());
            short heard = rade!.Rx.Process((short)Math.Clamp(modem + noise * g, -32768, 32767));
            if (i > n / 2) { speech += (double)heard * heard; count++; }
            if (i == n - 1) RadeSession.TryGetRx(out _, out snr);
        }
        return (rade!.Rx.GetSyncStats().TotalSec, Math.Sqrt(speech / count), snr);
    }

    /// <summary>12.22.2: an encoder that ran while receiving stopped the V2 callsign decode.</summary>
    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public void Encoder_rests_until_keyed(bool v1)
    {
        using var rade = RadeSession.Open(v1, out string error);
        Assert.True(rade != null, error);
        int Sent() { int n = 0; for (int i = 0; i < Rate; i++) if (rade!.Tx.Process(Voice(i)) != 0) n++; return n; }
        Assert.Equal(0, Sent());
        rade!.Tx.Resume();
        Assert.True(Sent() > Rate / 2);
    }

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public void Clean_signal_syncs_and_gives_speech(bool v1)
    {
        var (sync, rms, _) = RoundTrip(v1, 0);
        Assert.True(sync > 5, $"in sync only {sync:0.0} s of 8");
        Assert.True(rms > 200, $"no speech out (rms {rms:0})");
    }

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public void Noisy_signal_still_syncs(bool v1)
    {
        var (sync, _, snr) = RoundTrip(v1, 3000);
        Assert.True(sync > 4, $"in sync only {sync:0.0} s of 8, SNR {snr:0} dB");
    }

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public void Noise_alone_does_not_sync(bool v1)
    {
        var (sync, _, _) = RoundTrip(v1, 3000, signal: false);
        Assert.True(sync < 1, $"false sync {sync:0.0} s");
    }
}
