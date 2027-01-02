using Xunit;

namespace MSCC.Tests;

/// <summary>Connect / Disconnect pressed quickly (2027-01-02: the client hung in an endless receive loop).</summary>
public class QuickConnectTests
{
    /// <summary>Waits as if servers were starting; starts none.</summary>
    private sealed class SlowService : MSCC.Core.Services.UdpRadioService
    {
        public int Launches;
        public SlowService(int port) : base("127.0.0.1", port) { }
        protected override Task LaunchBackendsAndWaitAsync(CancellationToken t)
        {
            Launches++;
            return Task.Delay(500, t);
        }
    }

    [Fact]
    public async Task Second_start_while_connecting_is_ignored()
    {
        using var s = new FakeServer();
        var r = new SlowService(s.Port);
        var first = r.StartAsync();
        await r.StartAsync();
        await first;
        Assert.Equal(1, r.Launches);
        Assert.True(FakeServer.Wait(() => s.Commands.Contains("FE 1")));
        Assert.Equal(1, s.Commands.Count(c => c == "FE 1"));
        r.Stop();
    }

    [Fact]
    public async Task Stop_while_connecting_drops_the_start_and_connect_works_again()
    {
        using var s = new FakeServer();
        var r = new SlowService(s.Port);
        var first = r.StartAsync();
        r.Stop();
        Assert.Same(first, await Task.WhenAny(first, Task.Delay(3000)));
        await first;
        Assert.False(r.IsConnected);
        await Task.Delay(700);
        Assert.Empty(s.Commands);
        var again = r.StartAsync();      // at once after Stop, as the keyer change does
        r.Stop();
        await r.StartAsync();
        await again;
        Assert.True(r.IsConnected);
        Assert.True(FakeServer.Wait(() => s.Commands.Contains("FE 1")));
        Assert.Equal(1, s.Commands.Count(c => c == "FE 1"));
        r.Stop();
    }

    [Fact]
    public async Task A_closed_connection_cannot_be_started()
    {
        using var s = new FakeServer();
        var t = new MSCC.Core.Protocol.UdpRadioTransport("127.0.0.1", s.Port);
        t.Dispose();
        var start = Task.Run(() => t.StartAsync());
        Assert.Same(start, await Task.WhenAny(start, Task.Delay(3000)));   // before: never came back
        await Assert.ThrowsAsync<ObjectDisposedException>(() => start);
        Assert.False(t.IsConnected);
    }
}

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
