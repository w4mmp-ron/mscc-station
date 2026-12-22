using System.Net;
using System.Net.Sockets;
using System.Runtime.CompilerServices;
using MSCC.Core.Logging;
using Xunit;

[assembly: CollectionBehavior(DisableTestParallelization = true)]   // one RADE engine, timing tests

namespace MSCC.Tests;

internal static class TestSetup
{
    /// <summary>Log to a temp folder: the normal start-up would delete the user's own mscc.log.</summary>
    [ModuleInitializer]
    internal static void Init() =>
        DebugMonitor.Initialize(Path.Combine(Path.GetTempPath(), "mscc-tests-log"));
}

/// <summary>Pretends to be ms-sdr on a free loopback port. No radio, no real server.</summary>
internal sealed class FakeServer : IDisposable
{
    private readonly UdpClient _udp = new(new IPEndPoint(IPAddress.Loopback, 0));
    private readonly List<byte[]> _got = new();
    private IPEndPoint? _client;
    private volatile bool _run = true;

    public int Port => ((IPEndPoint)_udp.Client.LocalEndPoint!).Port;
    /// <summary>Send a keep-alive back for every keep-alive received, as a live server would.</summary>
    public volatile bool Alive = true;

    public FakeServer()
    {
        var t = new Thread(() =>
        {
            while (_run)
            {
                try
                {
                    IPEndPoint from = new(IPAddress.Any, 0);
                    var p = _udp.Receive(ref from);
                    _client = from;
                    lock (_got) _got.Add(p);
                    if (Alive && p[0] == 0xF4) _udp.Send(new byte[] { 0xF4, 1, 0, 0, 0 }, 5, from);
                }
                catch (SocketException) { }
                catch (ObjectDisposedException) { return; }
            }
        }) { IsBackground = true };
        t.Start();
    }

    public void Send(byte op, int value)
    {
        var b = new byte[5];
        b[0] = op;
        BitConverter.GetBytes(value).CopyTo(b, 1);
        _udp.Send(b, 5, _client!);
    }

    /// <summary>A server message: [0x0B][0x30][text].</summary>
    public void SendText(string text)
    {
        var b = new byte[] { 0x0B, 0x30 }.Concat(System.Text.Encoding.ASCII.GetBytes(text)).Append((byte)0).ToArray();
        _udp.Send(b, b.Length, _client!);
    }

    /// <summary>Commands received so far, keep-alives left out: "BA 1" = opcode BA, value 1.</summary>
    public List<string> Commands
    {
        get
        {
            lock (_got)
                return _got.Where(p => p[0] != 0xF4)
                    .Select(p => $"{p[0]:X2} {(p.Length >= 3 ? BitConverter.ToInt16(p, 1) : 0)}").ToList();
        }
    }

    public void Forget() { lock (_got) _got.Clear(); }

    public static bool Wait(Func<bool> until, int ms = 3000)
    {
        for (int i = 0; i < ms / 10; i++) { if (until()) return true; Thread.Sleep(10); }
        return until();
    }

    public void Dispose() { _run = false; _udp.Dispose(); }
}
