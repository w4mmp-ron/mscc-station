using System.Diagnostics;
using MSCC.Wpf.RemoteAudio;
using Xunit;
using Xunit.Abstractions;

namespace MSCC.Tests;

/// <summary>
/// RADE as it arrives from the air: the encoder's signal is put on I/Q as a USB station (with noise),
/// saved as an I/Q file, played through the real sdrcore-recv chain (test_recv_chain, in WSL), and the
/// receiver's audio goes to the RADE decoder. Needs tests/servers built first; run-tests.ps1 does that.
/// </summary>
public class RadeThroughReceiverTests
{
    private readonly ITestOutputHelper _log;
    public RadeThroughReceiverTests(ITestOutputHelper log) => _log = log;

    private const string Player = "/tmp/mscc-core-tests/test_recv_chain";

    private static (int code, string text) Wsl(params string[] args)
    {
        try
        {
            var i = new ProcessStartInfo("wsl.exe") { RedirectStandardOutput = true, RedirectStandardError = true };
            foreach (var a in new[] { "-d", "Debian", "--" }.Concat(args)) i.ArgumentList.Add(a);
            using var p = Process.Start(i)!;
            string s = p.StandardOutput.ReadToEnd();
            p.WaitForExit();
            return (p.ExitCode, s);
        }
        catch (System.ComponentModel.Win32Exception e) { return (-1, e.Message); }
    }

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public void Iq_file_through_the_receiver_decodes(bool v1)
    {
        if (Wsl("test", "-x", Player).code != 0)
        {
            Assert.True(Environment.GetEnvironmentVariable("MSCC_TESTS_ALL") == null, "receiver test program is missing");
            _log.WriteLine("SKIPPED: build tests/servers first (run-tests.ps1)");
            return;
        }
        string dir = Path.Combine(Path.GetTempPath(), "mscc-tests-iq");
        Directory.CreateDirectory(dir);
        string name = v1 ? "rade-v1" : "rade-v2";
        string iq = Path.Combine(dir, name + "-iq.wav"), af = Path.Combine(dir, name + "-audio.wav");
        File.Delete(af);

        using var rade = RadeSession.Open(v1, out string error);
        Assert.True(rade != null, error);
        int n = 48000 * 8;
        var modem = new double[n];
        rade!.Tx.Resume();   // key-down: the encoder rests until then
        for (int i = 0; i < n; i++) modem[i] = rade!.Tx.Process(RadeTests.Voice(i)) / 32768.0;
        WriteIq(iq, modem);

        var (code, text) = Wsl(Player, "play", Linux(iq), "USB", Linux(af));
        Assert.True(code == 0, text);
        float[] audio = ReadAudio(af);

        double speech = 0; int count = 0;
        for (int i = 0; i + 1 < audio.Length; i += 2)      // 96 kHz -> 48 kHz; audio stops at 2.7 kHz
        {
            short y = rade!.Rx.Process((short)Math.Clamp(audio[i] * 16000, -32768, 32767));
            if (i > audio.Length / 2) { speech += (double)y * y; count++; }
        }
        double sync = rade!.Rx.GetSyncStats().TotalSec, rms = Math.Sqrt(speech / count);
        _log.WriteLine($"{name}: in sync {sync:0.0} s, speech rms {rms:0}");
        Assert.True(sync > 4.5, $"in sync only {sync:0.0} s of 8");
        Assert.True(rms > 200, $"no speech out (rms {rms:0})");
    }

    private static string Linux(string p) => "/mnt/" + char.ToLowerInvariant(p[0]) + p[2..].Replace('\\', '/');

    /// <summary>USB on the dial frequency, in the radio's layout: 96 kHz, station at -(12000 + f) Hz.</summary>
    private static void WriteIq(string path, double[] af)
    {
        const int half = 150;
        var hil = new double[2 * half + 1];
        for (int k = -half; k <= half; k++)
            hil[k + half] = (k & 1) == 0 ? 0 : 2 / (Math.PI * k) * (0.54 + 0.46 * Math.Cos(Math.PI * k / half));
        var rnd = new Random(2);
        double Noise() => 0.002 * Math.Sqrt(-2 * Math.Log(1 - rnd.NextDouble())) * Math.Cos(2 * Math.PI * rnd.NextDouble());
        using var w = new BinaryWriter(File.Create(path));
        int frames = af.Length * 2;
        w.Write("RIFF"u8); w.Write(36 + frames * 8); w.Write("WAVEfmt "u8); w.Write(16);
        w.Write((short)3); w.Write((short)2); w.Write(96000); w.Write(96000 * 8); w.Write((short)8); w.Write((short)32);
        w.Write("data"u8); w.Write(frames * 8);
        double pr = 0, pi = 0;
        for (int i = 0; i < af.Length; i++)
        {
            double re = i >= half ? af[i - half] : 0, im = 0;
            for (int k = 0; k < hil.Length; k++) if (i - k >= 0 && hil[k] != 0) im += hil[k] * af[i - k];
            for (int h = 0; h < 2; h++)         // 48 -> 96 kHz, straight line between samples
            {
                double r = h == 0 ? (pr + re) / 2 : re, q = h == 0 ? (pi + im) / 2 : im;
                double p = 2 * Math.PI * ((12000L * (2L * i + h)) % 96000) / 96000.0;
                double zr = 0.05 * (r * Math.Cos(p) - q * Math.Sin(p)), zi = 0.05 * (r * Math.Sin(p) + q * Math.Cos(p));
                w.Write((float)(zr + Noise())); w.Write((float)(-zi + Noise()));
            }
            pr = re; pi = im;
        }
    }

    private static float[] ReadAudio(string path)
    {
        var b = File.ReadAllBytes(path);
        var f = new float[(b.Length - 44) / 4];
        Buffer.BlockCopy(b, 44, f, 0, f.Length * 4);
        return f;
    }
}
