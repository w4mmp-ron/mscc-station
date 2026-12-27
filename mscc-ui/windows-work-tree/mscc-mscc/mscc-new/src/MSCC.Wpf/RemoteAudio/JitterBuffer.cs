using MSCC.Core.Protocol;

namespace MSCC.Wpf.RemoteAudio;

/// <summary>
/// Thread-safe queue of PCM frames (already de-packetized).
/// Simple FIFO after reordering by sequence.
/// </summary>
public sealed class JitterBuffer
{
    private readonly object _gate = new();
    private readonly SortedDictionary<ushort, short[]> _ordered = new();
    private readonly Queue<short> _sampleQ = new(); // interleaved stream after reordering
    private ushort? _nextSeq;
    private const int MaxGap = 16;        // more missing packets than this: go straight on
    private const int RestartAfter = 5;   // this many old numbers in a row = a new stream
    private int _behindInARow;
    private bool _started;
    private int _channels = 1;
    private int _rate = 48000;

    // The delay used to grow only: each network stall was filled with silence, and the late audio stayed
    // queued behind it for good. What the player never needed during a whole window is now cut out.
    private const int TrimWindowSeconds = 5;
    private const int TrimSlackMs = 40;       // more than the prebuffer + this to spare: cut to the prebuffer
    private const int TrimFadeMs = 5;
    private int _windowRead;
    private int _windowLowest = int.MaxValue;

    /// <summary>Samples cut out to bring the delay back down.</summary>
    public int TrimmedSamples { get; private set; }

    public int PrebufferSamples { get; set; } = 48000 * 80 / 1000; // 80 ms @ 48k mono
    public int DroppedPackets { get; private set; }
    public int ReceivedPackets { get; private set; }
    public int QueuedSamples
    {
        get { lock (_gate) return _sampleQ.Count; }
    }

    public void Clear()
    {
        lock (_gate)
        {
            _ordered.Clear();
            _sampleQ.Clear();
            _nextSeq = null;
            _behindInARow = 0;
            _started = false;
            _windowRead = 0;
            _windowLowest = int.MaxValue;
            TrimmedSamples = 0;
            DroppedPackets = 0;
            ReceivedPackets = 0;
        }
    }

    public void Push(in AudioPacketHeader hdr, ReadOnlySpan<byte> pcmBytes)
    {
        ReceivedPackets++;
        int n = pcmBytes.Length / 2;
        var pcm = new short[n];
        for (int i = 0; i < n; i++)
            pcm[i] = (short)(pcmBytes[i * 2] | (pcmBytes[i * 2 + 1] << 8));

        lock (_gate)
        {
            _channels = hdr.Channels is 1 or 2 ? hdr.Channels : 1;
            if (hdr.SampleRate > 0) _rate = (int)hdr.SampleRate;

            /* 2026-12-22: everything is measured as distance from the packet expected next (sequence
             * numbers wrap). Late packets and duplicates used to stay in the list for good; after the
             * next lost packet they looked like the first one waiting, and the audio stopped for up
             * to 200 packets (about 2 s). A sender restart or a longer outage did the same. */
            if (_nextSeq is not null)
            {
                int ahead = (short)(hdr.Sequence - _nextSeq.Value);
                if (ahead < 0)
                {
                    if (++_behindInARow < RestartAfter)
                        return;                     // late or duplicate: its place has been played
                    _ordered.Clear();               // several in a row: the sender started again
                    _nextSeq = hdr.Sequence;
                }
                else if (ahead >= MaxGap)
                {
                    DroppedPackets += ahead;        // long outage or restart: go on from here
                    _ordered.Clear();
                    _nextSeq = hdr.Sequence;
                }
                _behindInARow = 0;
            }

            _ordered[hdr.Sequence] = pcm;
            DrainOrderedToQueue();

            // Over a second waiting (long stall, or nothing is playing it): keep only the newest.
            if (_sampleQ.Count > Math.Max(_rate * _channels, 2 * PrebufferSamples))
                CutOldest(_sampleQ.Count - PrebufferSamples);
        }
    }

    private void DrainOrderedToQueue()
    {
        if (_nextSeq is null && _ordered.Count > 0)
            _nextSeq = _ordered.Keys.First();

        while (_nextSeq is not null && _ordered.Remove(_nextSeq.Value, out var block))
        {
            foreach (var s in block)
                _sampleQ.Enqueue(s);
            _nextSeq = (ushort)(_nextSeq.Value + 1);
        }

        // skip small gaps if next packets are waiting
        if (_nextSeq is not null && _ordered.Count > 0)
        {
            ushort next = _nextSeq.Value;
            ushort first = _ordered.Keys.MinBy(k => (ushort)(k - next));
            DroppedPackets += (ushort)(first - next);
            _nextSeq = first;
            DrainOrderedToQueue();
        }

        if (!_started && _sampleQ.Count >= PrebufferSamples)
            _started = true;
    }

    /// <summary>
    /// Fill interleaved PCM (source channel count). Returns sample count written (not frames).
    /// Pads with zeros if underrun after started; returns silence if not yet prebuffered.
    /// </summary>
    public int ReadSamples(Span<short> dest, int sourceChannels)
    {
        lock (_gate)
        {
            if (!_started)
            {
                dest.Clear();
                return dest.Length;
            }

            int i = 0;
            while (i < dest.Length)
            {
                if (_sampleQ.Count > 0)
                    dest[i++] = _sampleQ.Dequeue();
                else
                    dest[i++] = 0;
            }
            TrimDelay(dest.Length);
            return dest.Length;
        }
    }

    private void TrimDelay(int justRead)
    {
        _windowLowest = Math.Min(_windowLowest, _sampleQ.Count);
        _windowRead += justRead;
        if (_windowRead < TrimWindowSeconds * _rate * _channels)
            return;
        int spare = _windowLowest;
        _windowRead = 0;
        _windowLowest = int.MaxValue;
        if (spare > PrebufferSamples + TrimSlackMs * _rate / 1000 * _channels)
            CutOldest(spare - PrebufferSamples);
    }

    /// <summary>Drop the oldest samples (whole frames), with a short crossfade over the cut.</summary>
    private void CutOldest(int samples)
    {
        int drop = Math.Min(samples, _sampleQ.Count);
        drop -= drop % _channels;
        if (drop <= 0)
            return;
        var q = _sampleQ.ToArray();
        int fade = Math.Min(TrimFadeMs * _rate / 1000 * _channels, Math.Min(drop, q.Length - drop));
        _sampleQ.Clear();
        for (int i = 0; i < fade; i++)
        {
            float t = (i + 1f) / (fade + 1);
            _sampleQ.Enqueue((short)(q[i] * (1 - t) + q[drop + i] * t));
        }
        for (int i = drop + fade; i < q.Length; i++)
            _sampleQ.Enqueue(q[i]);
        TrimmedSamples += drop;
    }

    public int SourceChannels
    {
        get { lock (_gate) return _channels; }
    }
}
