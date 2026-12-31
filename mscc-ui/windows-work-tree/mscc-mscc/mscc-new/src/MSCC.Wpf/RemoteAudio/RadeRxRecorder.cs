using System.Collections.Concurrent;
using System.IO;

namespace MSCC.Wpf.RemoteAudio;

/// <summary>
/// Saves received RADE overs (Ron 2026-12-31): two WAV files each in %LOCALAPPDATA%\MSCC-NET9\rade-rx,
/// "-signal" (8 kHz, what goes into the decoder, from 5 s before sync, so it can be decoded again) and
/// "-voice" (16 kHz, the decoded speech). An over starts and ends as in <see cref="RadeOverLog"/>.
/// Frame: playback thread. Status, TryReadLine: any thread. Files are written in the background.
/// </summary>
internal sealed class RadeRxRecorder
{
    private const int SignalRate = 8000, VoiceRate = 16000;
    private const int Before = 5 * SignalRate;
    private const int MinSync = SignalRate;             // under 1 s in sync in all: not saved, as the log line
    private const int MaxVoice = 300 * VoiceRate;       // 5 minutes per over
    internal const int Keep = 20;                       // overs, two files each

    /// <summary>Record tick box in the RADE window (REMOTE_RADE_RECORD).</summary>
    public static volatile bool Enabled;

    public static string Folder { get; internal set; } =
        Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "MSCC-NET9", "rade-rx");

    private static readonly object s_disk = new();      // one over at a time is written and tidied up

    private readonly string _mode;
    private readonly object _lock = new();
    private readonly short[] _before = new short[Before];
    private int _beforeAt, _beforeCount;
    private readonly ConcurrentQueue<string> _lines = new();

    private bool _recording;
    private bool _skipRest;                             // time limit reached: wait for the next over
    private Pcm _signal = new(), _voice = new();
    private int _elapsed;                               // length of the over so far, in voice samples
    private long _sync;
    private string _calls = "";
    private DateTime _start;
    private string _message = "Ready";
    private bool _failed;
    private Task _saving = Task.CompletedTask;

    /// <param name="mode">"V1" or "V2", for the file names.</param>
    public RadeRxRecorder(string mode) => _mode = mode;

    /// <summary>After every modem frame: the signal that went in and the speech that came out (may be none).</summary>
    public void Frame(bool inOver, bool sync, string calls, short[] signal, int signalCount, short[] voice, int voiceCount)
    {
        lock (_lock)
        {
            try
            {
                if (!inOver) _skipRest = false;
                if (!_recording && inOver && Enabled && !_skipRest) Begin();
                if (_recording)
                {
                    _signal.Add(signal, signalCount);
                    _elapsed += signalCount * (VoiceRate / SignalRate);
                    if (voiceCount > 0)
                    {
                        // A sync drop keeps its length. Not every block brings speech (V2: every second one).
                        int gap = _elapsed - voiceCount - _voice.Count;
                        if (gap > VoiceRate / 4) _voice.AddSilence(gap);
                        _voice.Add(voice, voiceCount);
                    }
                    if (sync) _sync += signalCount;
                    _calls = calls;
                    if (_elapsed >= MaxVoice) { _skipRest = true; End(); }
                    else if (!inOver || !Enabled) End();
                }
                Remember(signal, signalCount);
            }
            catch (Exception ex)                        // never into the sound
            {
                Drop();
                Failed(ex);
            }
        }
    }

    /// <summary>Text below the receive tick boxes, "" while Record is off. failed = show it as a warning.</summary>
    public string Status(out bool failed)
    {
        lock (_lock)
        {
            failed = false;
            if (_recording) return "Recording " + Time(_elapsed);
            if (!Enabled) return "";
            failed = _failed;
            return _message;
        }
    }

    /// <summary>Next line for the log. False if there is none.</summary>
    public bool TryReadLine(out string line) => _lines.TryDequeue(out line!);

    /// <summary>RADE is being turned off: save the over so far, and give the files a moment.</summary>
    public void Close()
    {
        Task saving;
        lock (_lock)
        {
            if (_recording) End();
            saving = _saving;
        }
        saving.Wait(3000);
    }

    private void Begin()
    {
        _signal = new Pcm();
        _voice = new Pcm();
        _elapsed = 0;
        _sync = 0;
        _calls = "";
        _start = DateTime.Now;
        int from = (_beforeAt - _beforeCount + Before) % Before;
        int first = Math.Min(_beforeCount, Before - from);
        _signal.Add(_before.AsSpan(from, first));
        _signal.Add(_before.AsSpan(0, _beforeCount - first));
        _recording = true;
    }

    private void End()
    {
        Pcm signal = _signal, voice = _voice;
        string calls = _calls;
        string stem = $"rade-rx-{_start:yyyyMMdd-HHmmss}-{_mode}{NamePart(calls)}";
        bool keep = _sync >= MinSync;
        Drop();
        if (!keep) return;
        _saving = _saving.ContinueWith(_ => Save(stem, signal, voice, calls), TaskScheduler.Default);
    }

    private void Drop()
    {
        _recording = false;
        _signal = new Pcm();
        _voice = new Pcm();
    }

    private void Remember(short[] signal, int count)
    {
        for (int i = 0; i < count; i++)
        {
            _before[_beforeAt] = signal[i];
            if (++_beforeAt == Before) _beforeAt = 0;
        }
        _beforeCount = Math.Min(Before, _beforeCount + count);
    }

    private void Save(string stem, Pcm signal, Pcm voice, string calls)
    {
        string signalFile = Path.Combine(Folder, stem + "-signal.wav");
        string voiceFile = Path.Combine(Folder, stem + "-voice.wav");
        try
        {
            lock (s_disk)
            {
                try
                {
                    Directory.CreateDirectory(Folder);
                    signal.WriteWav(signalFile, SignalRate);
                    voice.WriteWav(voiceFile, VoiceRate);
                }
                catch                                   // no half files
                {
                    TryDelete(signalFile);
                    TryDelete(voiceFile);
                    throw;
                }
                DeleteOld();
            }
            lock (_lock)
            {
                _failed = false;
                _message = $"Saved {Time(voice.Count)}{(calls.Length > 0 ? " " + calls : "")}";
            }
            _lines.Enqueue($"over saved: {stem}-signal.wav and -voice.wav");
        }
        catch (Exception ex)
        {
            lock (_lock) Failed(ex);
        }
    }

    private void Failed(Exception ex)
    {
        const int diskFull = unchecked((int)0x80070070);
        string why = ex.HResult == diskFull ? "disk full" : ex.Message;
        _failed = true;
        _message = "Not saved: " + why;
        _lines.Enqueue("over not saved: " + why);
    }

    private static void DeleteOld()
    {
        try
        {
            var old = new DirectoryInfo(Folder).GetFiles("rade-rx-*.wav")
                .GroupBy(f => f.Name[..f.Name.LastIndexOf('-')])
                .OrderByDescending(g => g.Key, StringComparer.Ordinal).Skip(Keep);
            foreach (var over in old)
                foreach (var f in over) TryDelete(f.FullName);
        }
        catch { /* folder busy: next time */ }
    }

    private static void TryDelete(string file)
    {
        try { File.Delete(file); } catch { /* open in a player: next time */ }
    }

    /// <summary>Callsigns come from the air: only letters and digits go into a file name.</summary>
    private static string NamePart(string calls)
    {
        string s = new(calls.Select(c => char.IsAsciiLetterOrDigit(c) ? c : '_').Take(40).ToArray());
        return s.Length > 0 ? "-" + s : "";
    }

    private static string Time(int voiceSamples)
    {
        int s = voiceSamples / VoiceRate;
        return $"{s / 60}:{s % 60:00}";
    }

    /// <summary>Samples in blocks of about 1-2 s, so a long over never has to be copied while it grows.</summary>
    private sealed class Pcm
    {
        private const int Block = 16000;
        private readonly List<short[]> _blocks = new();

        public int Count { get; private set; }

        public void Add(short[] samples, int count) => Add(samples.AsSpan(0, count));

        public void Add(ReadOnlySpan<short> samples)
        {
            while (samples.Length > 0)
            {
                var room = Room();
                int n = Math.Min(room.Length, samples.Length);
                samples[..n].CopyTo(room);
                samples = samples[n..];
                Count += n;
            }
        }

        public void AddSilence(int count)
        {
            while (count > 0)
            {
                int n = Math.Min(Room().Length, count);  // new blocks are zero already
                count -= n;
                Count += n;
            }
        }

        private Span<short> Room()
        {
            if (Count == _blocks.Count * Block) _blocks.Add(new short[Block]);
            return _blocks[^1].AsSpan(Count % Block);
        }

        public void WriteWav(string file, int rate)
        {
            using var fs = new FileStream(file, FileMode.Create);
            using var w = new BinaryWriter(fs);
            int bytes = Count * 2;
            w.Write("RIFF"u8); w.Write(36 + bytes); w.Write("WAVE"u8);
            w.Write("fmt "u8); w.Write(16); w.Write((short)1); w.Write((short)1);
            w.Write(rate); w.Write(rate * 2); w.Write((short)2); w.Write((short)16);
            w.Write("data"u8); w.Write(bytes);
            for (int i = 0; i < Count; i += Block)
                w.Write(System.Runtime.InteropServices.MemoryMarshal.AsBytes(_blocks[i / Block].AsSpan(0, Math.Min(Block, Count - i))));
        }
    }
}
