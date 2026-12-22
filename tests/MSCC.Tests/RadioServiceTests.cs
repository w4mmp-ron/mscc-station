using MSCC.Core.Services;
using Xunit;

namespace MSCC.Tests;

public class RadioServiceTests
{
    internal static async Task<UdpRadioService> Connect(FakeServer s)
    {
        var r = new UdpRadioService("127.0.0.1", s.Port);
        await r.StartAsync(launchSubsystems: false);
        Assert.True(FakeServer.Wait(() => s.Commands.Contains("FE 1")), "no connect command");
        return r;
    }

    [Fact]
    public async Task Connect_reports_then_leaves_without_stopping_the_servers()
    {
        using var s = new FakeServer();
        var r = await Connect(s);
        long freq = 0;
        r.FrequencyReported += f => freq = f;
        s.Send(0xBB, 14074000);
        Assert.True(FakeServer.Wait(() => freq == 14074000));
        r.Stop();
        Assert.True(FakeServer.Wait(() => s.Commands.Contains("FE 0")), "did not say it is leaving");
        Assert.DoesNotContain(s.Commands, c => c.StartsWith("FF"));   // STOP only if this client launched them
        Assert.False(r.IsConnected);
    }

    [Fact]
    public async Task Can_connect_again_after_stop()
    {
        using var s = new FakeServer();
        var r = await Connect(s);
        r.Stop();
        s.Forget();
        await r.StartAsync(launchSubsystems: false);
        Assert.True(FakeServer.Wait(() => s.Commands.Contains("FE 1")));
        r.Stop();
    }
}
