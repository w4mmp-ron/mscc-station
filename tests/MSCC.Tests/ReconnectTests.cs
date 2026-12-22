using Xunit;

namespace MSCC.Tests;

public class ReconnectTests
{
    private const string Ask = "FE 257";   // 0xFE 01 01

    private static async Task<MSCC.Core.Services.UdpRadioService> ConnectFast(FakeServer s)
    {
        var r = await RadioServiceTests.Connect(s);
        r.ReconnectAfterMs = 600;
        r.ReconnectIntervalMs = 200;
        s.Forget();
        return r;
    }

    [Fact]
    public async Task Nothing_extra_is_sent_while_the_server_is_alive()
    {
        using var s = new FakeServer();
        var r = await ConnectFast(s);
        await Task.Delay(1500);
        Assert.DoesNotContain(Ask, s.Commands);
        r.Stop();
    }

    [Fact]
    public async Task Silent_server_is_asked_until_it_gives_the_session_back()
    {
        using var s = new FakeServer();
        var r = await ConnectFast(s);
        var order = new List<string>();
        r.SessionRestored += () => { lock (order) order.Add("restored"); };
        r.FrequencyReported += _ => { lock (order) order.Add("freq"); };
        s.Alive = false;
        Assert.True(FakeServer.Wait(() => s.Commands.Count(c => c == Ask) >= 3), "did not keep asking");
        s.Alive = true;                         // back, and it had dropped the session: full state
        s.Send(0xF4, 1); s.Send(0xF6, 20); s.Send(0xBB, 14074000); s.Send(0xF5, 1);
        Assert.True(FakeServer.Wait(() => { lock (order) return order.Count == 2; }));
        Assert.Equal(new[] { "restored", "freq" }, order);   // handlers are ready before the reports
        await Task.Delay(500);
        s.Forget();
        await Task.Delay(1000);
        Assert.DoesNotContain(Ask, s.Commands);
        s.Send(0xF6, 40);                       // a CAT band change later is not a reconnect
        await Task.Delay(100);
        Assert.Equal(2, order.Count);
        r.Stop();
    }

    [Fact]
    public async Task Refused_client_does_not_keep_nagging()
    {
        using var s = new FakeServer { Alive = false };
        var r = await ConnectFast(s);
        s.SendText("SESSION IN USE - SINGLE CLIENT ONLY");
        await Task.Delay(1500);
        Assert.DoesNotContain(Ask, s.Commands);
        r.Stop();
    }

    [Fact]
    public async Task Short_break_with_the_session_kept_is_not_a_restore()
    {
        using var s = new FakeServer();
        var r = await ConnectFast(s);
        bool restored = false;
        r.SessionRestored += () => restored = true;
        s.Alive = false;
        Assert.True(FakeServer.Wait(() => s.Commands.Contains(Ask)));
        s.Alive = true;
        s.Send(0xB2, 1); s.Send(0xB3, 1); s.Send(0xF5, 1);
        await Task.Delay(300);
        s.Send(0xF6, 40);
        await Task.Delay(100);
        Assert.False(restored);
        r.Stop();
    }
}
