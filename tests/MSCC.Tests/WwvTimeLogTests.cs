using MSCC.Core.Services;
using Xunit;

namespace MSCC.Tests;

public class WwvTimeLogTests
{
    private static readonly DateTime T = new(2026, 12, 29, 5, 10, 58, DateTimeKind.Utc);
    private static uint Unix(int s) => (uint)new DateTimeOffset(T.AddSeconds(s)).ToUnixTimeSeconds();

    [Fact]
    public void Only_times_are_logged_the_first_and_one_a_minute()
    {
        var log = new WwvTimeLog();
        Assert.Null(log.Next(0, T));
        Assert.Null(log.Next(1, T));
        Assert.Equal(" WWV time: 2026-12-29 05:10:58 UTC (PC clock +0.2 s)", log.Next(Unix(0), T.AddSeconds(0.2)));
        Assert.Null(log.Next(Unix(1), T.AddSeconds(1)));
        Assert.Equal(" WWV time: 2026-12-29 05:11:00 UTC (PC clock -0.3 s)", log.Next(Unix(2), T.AddSeconds(1.7)));
        for (int s = 3; s < 62; s++) Assert.Null(log.Next(Unix(s), T));
        Assert.StartsWith(" WWV time: 2026-12-29 05:12:00", log.Next(Unix(62), T.AddSeconds(62)));
        Assert.Null(log.Next(1, T));
        Assert.StartsWith(" WWV time: 2026-12-29 05:12:01", log.Next(Unix(63), T.AddSeconds(63)));   // found again
        Assert.Null(log.Next(0, T));
    }
}
