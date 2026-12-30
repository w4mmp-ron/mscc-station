using MSCC.Core.Services;
using Xunit;

namespace MSCC.Tests;

public class FreqCalTests
{
    [Fact]
    public async Task Result_from_the_server_arrives_with_its_sign()
    {
        using var s = new FakeServer();
        var r = await RadioServiceTests.Connect(s);
        var cal = new FreqCal();
        r.CalResultReported += cal.Report;
        s.Send(0xAD, 2 | (-200 << 8));
        s.Send(0xAD, 3 | (-96 << 8));
        Assert.False(cal.FromNewServer);
        s.Send(0xAD, 4 | (45 << 8));
        Assert.True(FakeServer.Wait(() => cal.FromNewServer));
        Assert.Equal((-2.0, -96, 45, 0), (cal.ErrorHz, cal.NewPpm, cal.SignalDb, cal.Reason));
        s.Send(0xAD, 4 | (12 << 8) | (1 << 16));
        Assert.True(FakeServer.Wait(() => cal.Reason == FreqCal.Weak));
        await r.StoreCalCheckAsync();
        Assert.True(FakeServer.Wait(() => s.Commands.Contains("62 2")));
        r.Stop();
    }

    [Fact]
    public void Question_says_what_will_be_stored()
    {
        var c = new FreqCal();
        c.Report(2, -204); c.Report(3, -96); c.Report(4, 45);
        string q = c.StoreQuestion(20_000_000, -86);
        Assert.Contains("-2.0 Hz off at 20000.000 kHz", q);
        Assert.Contains("now: -0.86 ppm", q);
        Assert.Contains("New correction: -0.96 ppm", q);
        Assert.Contains("45 dB", q);
        Assert.Equal("Error now -2.0 Hz (good)\r\nCorrection -0.86 ppm   Signal 45 dB over the noise", c.Detail(false, -2, -86));
        c.Report(2, -3);
        Assert.StartsWith("Error now 0.0 Hz", c.Detail(false, 0, null));
    }

    [Fact]
    public void No_question_when_nothing_would_change()
    {
        var c = new FreqCal();
        Assert.False(c.AlreadyCorrect(-96));
        c.Report(3, -98); c.Report(4, 61);
        Assert.True(c.AlreadyCorrect(-96));
        Assert.False(c.AlreadyCorrect(-95));
        Assert.False(c.AlreadyCorrect(null));
        c.Report(4, 61 | FreqCal.TooFar << 8);
        Assert.False(c.AlreadyCorrect(-98));
    }

    [Fact]
    public void Older_server_whole_Hz_only()
    {
        var c = new FreqCal();
        Assert.False(c.FromNewServer);
        Assert.Equal("Was -10 Hz off, now corrected. Run CHECK.\r\nCorrection -1.46 ppm", c.Detail(true, -10, -146));
        Assert.Equal("", c.FailText());
    }

    [Theory]
    [InlineData(20_000_000, true)]
    [InlineData(9_996_000, true)]
    [InlineData(198_000, true)]
    [InlineData(1_010_000, false)]
    [InlineData(20_000_100, false)]
    public void Only_listed_stations_need_no_question(long hz, bool known) => Assert.Equal(known, FreqCal.IsKnownCarrier(hz));

    [Fact]
    public void Every_failure_has_a_text()
    {
        var c = new FreqCal();
        for (int reason = 1; reason <= 4; reason++) { c.Report(4, reason << 8); Assert.NotEqual("", c.FailText()); }
    }
}
