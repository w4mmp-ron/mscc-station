using System.Net;
using System.Net.Sockets;

namespace MSCC.Avalonia.Services;

/// <summary>
/// Active SWR meter setting: an IP is used as written. A name is resolved to the
/// first IPv4 address, cached for five minutes. The lookup is injectable so a
/// desk test does not use DNS. Callers must not invoke this on the UDP thread.
/// </summary>
public sealed class SwrMeterHostResolver
{
    public static readonly TimeSpan CacheFor = TimeSpan.FromMinutes(5);

    public delegate Task<IPAddress[]?> Lookup(string host, CancellationToken cancellationToken);

    private readonly Lookup _lookup;
    private readonly Func<DateTime> _utcNow;
    private readonly object _gate = new();
    private readonly Dictionary<string, CacheHit> _cache = new(StringComparer.OrdinalIgnoreCase);
    private readonly Dictionary<string, Task<string?>> _pending = new(StringComparer.OrdinalIgnoreCase);

    public SwrMeterHostResolver(Lookup? lookup = null, Func<DateTime>? utcNow = null)
    {
        _lookup = lookup ?? DefaultLookup;
        _utcNow = utcNow ?? (() => DateTime.UtcNow);
    }

    public enum Kind { Empty, Address, Resolved, Pending, Failed }

    public readonly record struct Outcome(Kind Kind, string? Filter, string ResetTarget, string IniIp)
    {
        public static Outcome Empty { get; } = new(Kind.Empty, null, "", "");

        public static Outcome FromAddress(string ip) => new(Kind.Address, ip, ip, ip);

        public static Outcome FromResolved(string ip) => new(Kind.Resolved, ip, ip, ip);

        public static Outcome PendingName(string name) => new(Kind.Pending, null, name, "");

        public static Outcome FailedName(string name) => new(Kind.Failed, null, name, "");
    }

    public static bool IsIpAddress(string? text) =>
        IPAddress.TryParse((text ?? "").Trim(), out _);

    public static bool IsHostName(string? text)
    {
        string t = (text ?? "").Trim();
        return t.Length > 0 && !IsIpAddress(t);
    }

    /// <summary>Cached or literal result. Does not start a lookup.</summary>
    public Outcome Peek(string? setting)
    {
        string text = (setting ?? "").Trim();
        if (text.Length == 0)
            return Outcome.Empty;
        if (IsIpAddress(text))
            return Outcome.FromAddress(text);
        lock (_gate)
        {
            if (TryFresh(text, out string ip))
                return Outcome.FromResolved(ip);
        }
        return Outcome.PendingName(text);
    }

    /// <summary>
    /// IP settings return immediately. Names use the cache or the lookup.
    /// A failed lookup returns a null filter and does not fill the cache.
    /// </summary>
    public async Task<Outcome> ResolveAsync(string? setting, CancellationToken cancellationToken = default)
    {
        string text = (setting ?? "").Trim();
        if (text.Length == 0)
            return Outcome.Empty;
        if (IsIpAddress(text))
            return Outcome.FromAddress(text);

        Task<string?> task;
        lock (_gate)
        {
            if (TryFresh(text, out string ip))
                return Outcome.FromResolved(ip);
            if (!_pending.TryGetValue(text, out task!))
            {
                task = LookupCoreAsync(text);
                _pending[text] = task;
            }
        }

        string? resolved;
        try
        {
            resolved = await task.ConfigureAwait(false);
        }
        finally
        {
            lock (_gate)
            {
                if (_pending.TryGetValue(text, out Task<string?>? current) && ReferenceEquals(current, task))
                    _pending.Remove(text);
            }
        }

        if (cancellationToken.IsCancellationRequested && resolved == null)
            return Outcome.PendingName(text);
        return resolved == null ? Outcome.FailedName(text) : Outcome.FromResolved(resolved);
    }

    private bool TryFresh(string host, out string ip)
    {
        ip = "";
        if (!_cache.TryGetValue(host, out CacheHit? hit))
            return false;
        if (_utcNow() - hit.At >= CacheFor)
            return false;
        ip = hit.Ip;
        return true;
    }

    private async Task<string?> LookupCoreAsync(string host)
    {
        try
        {
            IPAddress[]? addrs = await _lookup(host, CancellationToken.None).ConfigureAwait(false);
            if (addrs == null)
                return null;
            foreach (IPAddress addr in addrs)
            {
                if (addr.AddressFamily != AddressFamily.InterNetwork)
                    continue;
                string ip = addr.ToString();
                lock (_gate)
                    _cache[host] = new CacheHit(ip, _utcNow());
                return ip;
            }
            return null;
        }
        catch
        {
            return null;
        }
    }

    private static async Task<IPAddress[]?> DefaultLookup(string host, CancellationToken cancellationToken)
    {
        return await Dns.GetHostAddressesAsync(host, cancellationToken).ConfigureAwait(false);
    }

    private sealed record CacheHit(string Ip, DateTime At);
}

/// <summary>
/// Relayed SWR fault decisions. The Settings meter box is not an input:
/// a fault forces RX once per latch and opens one popup per latch.
/// </summary>
public static class SwrFaultPolicy
{
    public readonly record struct Latch(bool Latched, bool Announced, bool DialogOpen);

    public readonly record struct ReadingDecision(bool ForceRx, bool Latch, bool LogHold);

    public readonly record struct PopupDecision(bool OpenPopup, bool Announce);

    public static ReadingDecision OnReading(Latch latch, bool fault)
    {
        if (!fault)
            return new ReadingDecision(false, latch.Latched, false);
        if (!latch.Latched)
            return new ReadingDecision(true, true, false);
        return new ReadingDecision(false, true, true);
    }

    public static PopupDecision OnServerFault(Latch latch)
    {
        if (latch.DialogOpen || latch.Announced)
            return new PopupDecision(false, latch.Announced);
        return new PopupDecision(true, true);
    }

    /// <summary>WPF: show the FWD/SWR face when the box is ticked or ms-sdr is relaying a meter.</summary>
    public static bool ShowFace(
        bool settingsEnabled,
        bool fromMsSdr,
        bool faultShown,
        bool txRf,
        bool ptt,
        bool tune,
        bool txFromServer)
        => (settingsEnabled || fromMsSdr)
           && (faultShown || txRf || ptt || tune || txFromServer);
}
