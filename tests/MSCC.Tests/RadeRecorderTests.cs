using MSCC.Wpf.RemoteAudio;
using Xunit;
using Xunit.Abstractions;

namespace MSCC.Tests;

/// <summary>Recording of received RADE overs, in a temporary folder (never the user's rade-rx).</summary>
public sealed class RadeRecorderTests : IDisposable
{
    private const int Frame = 320;   // 40 ms at 8 kHz, 640 samples of speech
    private readonly string _userFolder = RadeRxRecorder.Folder;
    private readonly string _dir = Path.Combine(Path.GetTempPath(), "mscc-tests-rade-rx-" + Guid.NewGuid().ToString("N"));
    private readonly ITestOutputHelper _log;

    public RadeRecorderTests(ITestOutputHelper log)
    {
        _log = log;
        RadeRxRecorder.Folder = _dir;
        RadeRxRecorder.Enabled = true;
    }

    public void Dispose()
    {
        RadeRxRecorder.Enabled = false;
        RadeRxRecorder.Folder = _userFolder;
        try { Directory.Delete(_dir, true); } catch { }
    }

    private static short[] Fill(int n, short v) { var a = new short[n]; Array.Fill(a, v); return a; }

    /// <summary>Seconds of frames: signal samples have the given value, speech is 100 while in sync.</summary>
    private static void Feed(RadeRxRecorder r, double seconds, bool inOver, bool sync, short signal, string call = "")
    {
        for (int i = 0; i < (int)Math.Round(seconds * 25); i++)
            r.Frame(inOver, sync, call, Fill(Frame, signal), Frame, Fill(2 * Frame, 100), sync ? 2 * Frame : 0);
    }

    private string[] Files() => Directory.Exists(_dir)
        ? Directory.GetFiles(_dir).Select(f => Path.GetFileName(f)!).OrderBy(f => f, StringComparer.Ordinal).ToArray() : Array.Empty<string>();

    private short[] Wav(string end, int rate)
    {
        byte[] b = File.ReadAllBytes(Path.Combine(_dir, Files().Single(f => f.EndsWith(end))));
        Assert.Equal(rate, BitConverter.ToInt32(b, 24));
        Assert.Equal(b.Length - 44, BitConverter.ToInt32(b, 40));
        var s = new short[(b.Length - 44) / 2];
        Buffer.BlockCopy(b, 44, s, 0, s.Length * 2);
        return s;
    }

    [Fact]
    public void Over_is_saved_with_the_five_seconds_before_it()
    {
        var r = new RadeRxRecorder("V2");
        Feed(r, 7, false, false, 1);            // before: only the last 5 s count
        Feed(r, 3, true, true, 2);
        Assert.Equal("Recording 0:03", r.Status(out _));
        Feed(r, 1, true, false, 3);             // sync drop
        Feed(r, 2, true, true, 4, "KF7LPX");
        Feed(r, 2, true, false, 5, "KF7LPX");   // the 2 s that end an over
        Feed(r, 0.04, false, false, 5, "KF7LPX");
        r.Close();

        Assert.Equal("Saved 0:06 KF7LPX", r.Status(out bool failed));
        Assert.False(failed);
        Assert.Equal(2, Files().Length);
        Assert.All(Files(), f => Assert.Matches(@"^rade-rx-\d{8}-\d{6}-V2-KF7LPX-(signal|voice)\.wav$", f));
        var signal = Wav("-signal.wav", 8000);
        Assert.Equal(8000 * 13 + Frame, signal.Length);
        Assert.All(signal.Take(40000), v => Assert.Equal(1, v));
        Assert.Equal(2, signal[40000]);
        var voice = Wav("-voice.wav", 16000);
        Assert.Equal(16000 * 6, voice.Length);  // the silence at the end is cut, the drop keeps its length
        Assert.All(voice.Skip(48000).Take(16000), v => Assert.Equal(0, v));
        Assert.Equal(100, voice[^1]);
        Assert.True(r.TryReadLine(out string line));
        Assert.StartsWith("over saved: rade-rx-", line);
    }

    /// <summary>V2 gives its speech with every second block: that must not stretch the voice.</summary>
    [Fact]
    public void Speech_in_every_second_block_keeps_its_length()
    {
        var r = new RadeRxRecorder("V2");
        for (int i = 0; i < 500; i++) r.Frame(true, true, "", Fill(160, 1), 160, Fill(640, 100), i % 2 == 1 ? 640 : 0);
        r.Close();
        var voice = Wav("-voice.wav", 16000);
        Assert.Equal(160000, voice.Length);
        Assert.DoesNotContain((short)0, voice);
    }

    [Fact]
    public void Short_sync_or_record_off_saves_nothing()
    {
        var r = new RadeRxRecorder("V2");
        Feed(r, 0.8, true, true, 2);
        Feed(r, 2, true, false, 2);
        Feed(r, 1, false, false, 2);
        Assert.Equal("Ready", r.Status(out _));
        RadeRxRecorder.Enabled = false;
        Feed(r, 5, true, true, 2);
        Feed(r, 1, false, false, 2);
        r.Close();
        Assert.Equal("", r.Status(out _));
        Assert.Empty(Files());
    }

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public void Record_or_RADE_turned_off_during_an_over_saves_it(bool record)
    {
        var r = new RadeRxRecorder("V1");
        Feed(r, 3, true, true, 2);
        if (record) { RadeRxRecorder.Enabled = false; Feed(r, 1, true, true, 2); }
        r.Close();
        Assert.Equal(2, Files().Length);
        Assert.InRange(Wav("-voice.wav", 16000).Length, 48000, 48000 + 2 * Frame);
    }

    [Fact]
    public void Stops_at_five_minutes_and_starts_again_with_the_next_over()
    {
        var r = new RadeRxRecorder("V2");
        Feed(r, 310, true, true, 2);
        Assert.False(r.Status(out _).StartsWith("Recording"));
        r.Close();
        Assert.Equal(300 * 16000, Wav("-voice.wav", 16000).Length);
        Feed(r, 1, false, false, 2);
        Feed(r, 1, true, true, 2);
        Assert.Equal("Recording 0:01", r.Status(out _));
    }

    [Fact]
    public void Keeps_the_newest_twenty_and_other_files()
    {
        Directory.CreateDirectory(_dir);
        for (int i = 0; i < 25; i++)
            foreach (string end in new[] { "signal", "voice" })
                File.WriteAllText(Path.Combine(_dir, $"rade-rx-20260101-0000{i:00}-V2{(i % 2 == 0 ? "-K0PFX" : "")}-{end}.wav"), "");
        File.WriteAllText(Path.Combine(_dir, "my own.wav"), "");
        var r = new RadeRxRecorder("V2");
        Feed(r, 3, true, true, 2);
        r.Close();
        Assert.Equal(2 * RadeRxRecorder.Keep + 1, Files().Length);
        Assert.Contains("my own.wav", Files());
        Assert.DoesNotContain(Files(), f => f.Contains("-000005-"));
        Assert.Contains("rade-rx-20260101-000006-V2-K0PFX-voice.wav", Files());
    }

    [Fact]
    public void A_folder_that_cannot_be_written_gives_a_message()
    {
        File.WriteAllText(_dir, "a file where the folder should be");
        var r = new RadeRxRecorder("V2");
        Feed(r, 3, true, true, 2);
        r.Close();
        Assert.StartsWith("Not saved: ", r.Status(out bool failed));
        Assert.True(failed);
        File.Delete(_dir);
        Feed(r, 0.04, false, false, 2);
        Feed(r, 3, true, true, 2);
        r.Close();
        Assert.Equal("Saved 0:03", r.Status(out failed));   // the next one works again
        Assert.False(failed);
    }

    /// <summary>Record beside AGC: overs sent are saved only while it is ticked.</summary>
    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public void Sent_over_is_saved_only_with_record_on(bool record)
    {
        string user = RadeTxStream.RecordFolder;
        RadeTxStream.RecordFolder = _dir;
        RadeTxStream.RecordEnabled = record;
        try
        {
            using var rade = RadeSession.Open(false, out string error);
            Assert.True(rade != null, error);
            rade!.Tx.Resume();
            for (int i = 0; i < 48000; i++) rade.Tx.Process(RadeTests.Voice(i));
            Assert.True(rade.Tx.InOver);
            rade.Tx.Stop();
            rade.Tx.Process(0);
            Assert.False(rade.Tx.InOver);
            bool saved = FakeServer.Wait(() => Files().Length > 0, record ? 3000 : 500);
            Assert.Equal(record, saved);
            Thread.Sleep(100);                  // let the file close before the folder goes
        }
        finally
        {
            RadeTxStream.RecordEnabled = true;
            RadeTxStream.RecordFolder = user;
        }
    }

    [Fact]
    public void Odd_callsigns_make_safe_file_names()
    {
        var r = new RadeRxRecorder("V2");
        Feed(r, 3, true, true, 2, @"..\W1/AB C:*?");
        r.Close();
        Assert.All(Files(), f => Assert.Contains("-V2-___W1_AB_C___-", f));
    }

    /// <summary>A whole over through the client's receiver, then the saved signal decoded once more.</summary>
    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public void Saved_signal_decodes_to_the_saved_voice(bool v1)
    {
        const int rate = 48000;
        using var rade = RadeSession.Open(v1, out string error);
        Assert.True(rade != null, error);
        var air = new short[rate * 24];         // 7 s noise, 14 s over, 3 s noise
        rade!.Tx.Resume();                      // no end of over: that would save into the user's rade-tx
        for (int i = 0; i < rate * 14; i++) air[rate * 7 + i] = rade.Tx.Process(RadeTests.Voice(i));
        var rnd = new Random(1);
        foreach (short s in air) rade.Rx.Process((short)Math.Clamp(s + rnd.Next(-600, 601), -32768, 32767));
        rade.Rx.Recorder.Close();
        _log.WriteLine(string.Join("\n", Files()) + "\n" + rade.Rx.Recorder.Status(out _));
        Assert.Equal(2, Files().Length);

        var signal = Wav("-signal.wav", 8000);
        var voice = Wav("-voice.wav", 16000);
        Assert.InRange(voice.Length / 16000.0, 13, 16);
        // Once more: the saved signal through the receiver again (8 -> 48 kHz), and its voice compared.
        Directory.Delete(_dir, true);
        using var again = RadeSession.Open(v1, out error);
        Assert.True(again != null, error);
        foreach (short s in signal)
            for (int k = 0; k < 6; k++) again!.Rx.Process(s);
        again!.Rx.Recorder.Close();
        var second = Wav("-voice.wav", 16000);
        double best = 0;
        double[] a = Loudness(voice), b = Loudness(second);
        for (int shift = -50; shift <= 50; shift++) best = Math.Max(best, Match(a, b, shift));
        _log.WriteLine($"voice {voice.Length / 16000.0:0.0} s, decoded again {second.Length / 16000.0:0.0} s, match {best:0.000}");
        Assert.InRange(second.Length / 16000.0, voice.Length / 16000.0 - 1, voice.Length / 16000.0 + 1);
        Assert.True(best > 0.9, $"match only {best:0.00}");
    }

    /// <summary>Loudness per 20 ms, 0 = digital silence (a sync drop).</summary>
    private static double[] Loudness(short[] s) => Enumerable.Range(0, s.Length / 320)
        .Select(i => Math.Log(1 + Math.Sqrt(s.Skip(i * 320).Take(320).Average(v => (double)v * v)))).ToArray();

    /// <summary>Correlation where both have speech; the first second is left out (level control settling).</summary>
    private static double Match(double[] a, double[] b, int shift)
    {
        var p = Enumerable.Range(50, a.Length - 50).Where(i => i + shift >= 50 && i + shift < b.Length)
            .Select(i => (x: a[i], y: b[i + shift])).Where(q => q.x > 0 && q.y > 0).ToArray();
        if (p.Length < a.Length / 2) return 0;
        double mx = p.Average(q => q.x), my = p.Average(q => q.y);
        return p.Sum(q => (q.x - mx) * (q.y - my)) / Math.Sqrt(p.Sum(q => (q.x - mx) * (q.x - mx)) * p.Sum(q => (q.y - my) * (q.y - my)));
    }
}
