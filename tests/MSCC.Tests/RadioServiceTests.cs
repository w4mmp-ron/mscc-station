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

public class StopWhileTransmittingTests
{
    [Fact]
    public async Task Stop_ends_the_transmit_this_client_started_before_leaving()
    {
        using var s = new FakeServer();
        var r = await RadioServiceTests.Connect(s);
        await r.SetTransmitAsync(true);
        await r.SetAutoTuneAsync(true);
        await r.SetCalibrationTuneAsync(true);
        await r.SetIqCalibrationTuneAsync(true);
        Assert.True(FakeServer.Wait(() => s.Commands.Contains("54 1")));
        s.Forget();
        r.Stop();
        Assert.True(FakeServer.Wait(() => s.Commands.Contains("FE 0")));
        var c = s.Commands;
        foreach (string off in new[] { "BA 0", "A6 0", "AC 0", "54 0" })
            Assert.InRange(c.IndexOf(off), 0, c.IndexOf("FE 0") - 1);
    }

    /// <summary>
    /// ms-sdr takes CMD_SET_STOP only from the connected client. Leaving first made it refuse the stop, and
    /// the client asked for its session again while it waited: the servers never stopped (radio test 2026-12-22).
    /// </summary>
    [Fact]
    public async Task Stop_stops_the_servers_it_launched_before_leaving_and_does_not_come_back()
    {
        using var s = new FakeServer();
        var r = await RadioServiceTests.Connect(s);
        typeof(MSCC.Core.Services.UdpRadioService)
            .GetField("_launchedSubsystemsThisSession", System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance)!
            .SetValue(r, true);                 // as if launched here; there are no processes to wait for
        s.Forget();
        s.Alive = false;                        // a stopping server is silent
        r.ReconnectAfterMs = 50;
        r.ReconnectIntervalMs = 50;
        r.Stop();                               // waits 0.5 s after the stop command
        Assert.True(FakeServer.Wait(() => s.Commands.Contains("FE 0") && s.Commands.Contains("FF 0")));
        var c = s.Commands;
        Assert.Equal(new[] { "FF 0", "FE 0" }, c.Skip(c.FindIndex(x => x is "FF 0" or "FE 0")));
    }

    [Fact]
    public async Task Stop_does_not_touch_transmit_it_did_not_start()
    {
        using var s = new FakeServer();
        var r = await RadioServiceTests.Connect(s);
        await r.SetTransmitAsync(true);
        await r.SetTransmitAsync(false);
        Assert.True(FakeServer.Wait(() => s.Commands.Contains("BA 0")));
        s.Forget();
        r.Stop();
        Assert.True(FakeServer.Wait(() => s.Commands.Contains("FE 0")));
        Assert.Equal(new[] { "FE 0" }, s.Commands);
    }
}

public class TxTimeLimitTests
{
    [Fact]
    public async Task Limit_is_sent_and_kept_in_range()
    {
        using var s = new FakeServer();
        var r = await RadioServiceTests.Connect(s);
        await r.SetTxTimeLimitAsync(10);
        await r.SetTxTimeLimitAsync(0);
        await r.SetTxTimeLimitAsync(500);
        Assert.True(FakeServer.Wait(() => s.Commands.Contains("D7 60")));
        Assert.Equal(new[] { "D7 10", "D7 0", "D7 60" }, s.Commands.Where(c => c.StartsWith("D7")));
        r.Stop();
    }

    [Theory]
    [InlineData("TRANSMIT TIME LIMIT\nTransmit stopped after 10 minutes.", false)]
    [InlineData("RADIO NOT ANSWERING\nTransmit is off.", false)]
    [InlineData("TRANSMIT TIME LIMIT\nTransmit stopped after 10 minutes.\nVOX was switched off.", true)]
    public async Task Client_is_told_when_the_server_stopped_transmit(string text, bool vox)
    {
        using var s = new FakeServer();
        var r = await RadioServiceTests.Connect(s);
        bool? told = null; string? shown = null;
        r.TransmitStoppedByServer += v => told = v;
        r.ServerErrorReported += t => shown = t;
        s.SendText(text);
        Assert.True(FakeServer.Wait(() => shown != null));
        Assert.Equal(vox, told);
        r.Stop();
    }
}
