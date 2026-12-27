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

    // Before 2026-12-22 each of these stopped the audio for about 200 packets (2 s).
    [Fact] public void Late_packet_then_a_loss() =>
        Assert.InRange(LongestStall(Run(0, 50).Concat(new[] { 51, 50 }).Concat(Run(52, 48)).Concat(Run(101, 500)), out _), 0, 2);
    [Fact] public void Duplicate_then_a_loss() =>
        Assert.InRange(LongestStall(Run(0, 50).Append(49).Concat(Run(50, 50)).Concat(Run(101, 500)), out _), 0, 2);
    [Fact] public void Late_packet_then_a_loss_across_the_wrap() =>
        Assert.InRange(LongestStall(Run(65500, 30).Concat(new[] { 65531, 65530 }).Concat(Run(65532, 6)).Concat(Run(65540, 500)), out _), 0, 2);
    [Fact] public void Sender_restart_from_zero() =>
        Assert.InRange(LongestStall(Run(5000, 200).Concat(Run(0, 500)), out _), 0, 5);
    [Fact] public void Sender_restart_with_a_higher_number() =>
        Assert.InRange(LongestStall(Run(0, 200).Concat(Run(20000, 500)), out _), 0, 1);
    [Fact] public void Outage_of_half_a_second() =>
        Assert.InRange(LongestStall(Run(0, 200).Concat(Run(250, 500)), out _), 0, 1);

    /// <summary>One packet in, one read out, count times. Returns the samples that came out.</summary>
    private static List<short> Play(JitterBuffer jb, ref int seq, int count, int ch, short value = 1000)
    {
        var got = new List<short>();
        var o = new short[Frames * ch];
        for (int i = 0; i < count; i++)
        {
            PushOne(jb, seq++, ch, value);
            jb.ReadSamples(o, ch);
            got.AddRange(o);
        }
        return got;
    }

    private static void PushOne(JitterBuffer jb, int seq, int ch, short value)
    {
        var pcm = new byte[Frames * ch * 2];
        for (int i = 0; i < pcm.Length; i += 2)
        {
            pcm[i] = (byte)value;
            pcm[i + 1] = (byte)(value >> 8);
        }
        jb.Push(new AudioPacketHeader { Sequence = (ushort)seq, FrameCount = Frames, Channels = (byte)ch, SampleRate = 48000 }, pcm);
    }

    // Before 2026-12-27 the delay of a network stall stayed for good.
    [Theory]
    [InlineData(1)]
    [InlineData(2)]
    public void Delay_after_a_stall_goes_away_without_a_gap(int ch)
    {
        int pre = 80 * 48 * ch;
        var jb = new JitterBuffer { PrebufferSamples = pre };
        int seq = 0;
        Play(jb, ref seq, 100, ch);
        for (int i = 0; i < 40; i++) PushOne(jb, seq++, ch, 1000);   // 400 ms more is waiting
        Assert.True(jb.QueuedSamples > 400 * 48 * ch);
        var got = Play(jb, ref seq, 1200, ch);                       // 12 s
        Assert.InRange(jb.QueuedSamples, pre - Frames * ch, pre + 40 * 48 * ch);
        Assert.Equal(0, jb.QueuedSamples % ch);
        Assert.All(got, s => Assert.InRange(s, 999, 1000));          // no silence, no click at the cut
    }

    [Fact]
    public void Normal_delay_is_left_alone()
    {
        var jb = new JitterBuffer { PrebufferSamples = 80 * 48 };
        int seq = 0;
        Play(jb, ref seq, 3000, 1);
        Assert.Equal(0, jb.TrimmedSamples);
    }

    [Fact]
    public void Nothing_playing_does_not_pile_up()
    {
        var jb = new JitterBuffer { PrebufferSamples = 80 * 48 };
        for (int i = 0; i < 1000; i++) PushOne(jb, i, 1, 1000);
        Assert.InRange(jb.QueuedSamples, 1, 48000);
    }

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
