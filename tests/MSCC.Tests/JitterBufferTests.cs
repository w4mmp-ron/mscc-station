using MSCC.Core.Protocol;
using MSCC.Wpf.RemoteAudio;
using Xunit;

namespace MSCC.Tests;

public class JitterBufferTests
{
    private const int Frames = 480;   // 10 ms per packet

    /// <summary>Feeds the packets; returns the longest run of packets during which no audio came out.</summary>
    internal static int LongestStall(IEnumerable<int> seqs, out JitterBuffer jb)
    {
        jb = new JitterBuffer { PrebufferSamples = 0 };
        var pcm = new byte[Frames * 2];
        var sink = new short[1 << 16];
        int stall = 0, worst = 0;
        foreach (int s in seqs)
        {
            jb.Push(new AudioPacketHeader { Sequence = (ushort)s, FrameCount = Frames, Channels = 1, SampleRate = 48000 }, pcm);
            int q = jb.QueuedSamples;
            stall = q > 0 ? 0 : stall + 1;
            worst = Math.Max(worst, stall);
            jb.ReadSamples(sink.AsSpan(0, q), 1);
        }
        return worst;
    }

    internal static IEnumerable<int> Run(int from, int count) => Enumerable.Range(from, count);

    [Fact] public void Clean_stream_never_stalls() => Assert.Equal(0, LongestStall(Run(0, 1000), out _));
    [Fact] public void Sequence_number_wrap_never_stalls() => Assert.Equal(0, LongestStall(Run(65000, 1500), out _));
    [Fact] public void One_lost_packet_is_skipped() =>
        Assert.InRange(LongestStall(Run(0, 100).Concat(Run(101, 500)), out _), 0, 1);

    [Fact]
    public void Swapped_packets_come_out_in_order()
    {
        var jb = new JitterBuffer { PrebufferSamples = 0 };
        foreach (int s in new[] { 0, 2, 1, 3 })
        {
            // packet s carries the value s; a gap of one is skipped at once, so 2 may overtake 1
            var pcm = new byte[] { (byte)s, 0 };
            jb.Push(new AudioPacketHeader { Sequence = (ushort)s, FrameCount = 1, Channels = 1, SampleRate = 48000 }, pcm);
        }
        var o = new short[jb.QueuedSamples];
        jb.ReadSamples(o, 1);
        Assert.Equal(o.OrderBy(x => x), o);
    }
}
