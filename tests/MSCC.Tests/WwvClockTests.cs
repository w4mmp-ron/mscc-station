using MSCC.Core.Services;
using Xunit;

namespace MSCC.Tests;

public class WwvClockTests
{
    private const uint T = 1798520400;   // 2026-12-29 05:00:00 UTC

    [Fact]
    public void Required_searching_time_and_required_again()
    {
        var c = new WwvClock();
        Assert.Equal(("WWV AM REQUIRED", ""), c.At(0));
        c.Report(1, 1000);
        Assert.Equal(("SEARCHING...", ""), c.At(1000));
        c.Report(T, 2000);
        Assert.Equal(("05:00:00", "29.12.26"), c.At(2000));
        c.Report(T + 1, 3000);
        Assert.Equal("05:00:01", c.At(3000).Time);
        c.Report(0, 4000);                       // tuned away
        Assert.Equal(("WWV AM REQUIRED", ""), c.At(4000));
    }

    [Fact]
    public void Required_five_seconds_after_the_last_message()
    {
        var c = new WwvClock();
        c.Report(T, 10000);
        Assert.Equal("05:00:00", c.At(15000).Time);
        Assert.Equal(("WWV AM REQUIRED", ""), c.At(15001));
        c.Report(T + 9, 19000);
        Assert.Equal("05:00:09", c.At(19000).Time);
        c.Clear();
        Assert.Equal(("WWV AM REQUIRED", ""), c.At(19000));
    }

    [Theory]
    [InlineData(0, 1005)]
    [InlineData(400, 605)]
    [InlineData(999, 6)]
    public void Clock_waits_until_just_after_the_next_second(int ms, int wait) =>
        Assert.Equal(wait, WwvClock.MsToNextSecond(new DateTime(2026, 12, 29, 5, 0, 0).AddMilliseconds(ms)));

    [Fact]
    public async Task Message_from_the_server_reaches_the_client()
    {
        using var s = new FakeServer();
        var r = await RadioServiceTests.Connect(s);
        uint? got = null;
        r.WwvTimeReported += v => got = v;
        s.Send(0x5C, 1);
        Assert.True(FakeServer.Wait(() => got == 1));
        s.Send(0x5C, unchecked((int)T));
        Assert.True(FakeServer.Wait(() => got == T));
        s.Send(0x5C, 0);
        Assert.True(FakeServer.Wait(() => got == 0));
        r.Stop();
    }
}
