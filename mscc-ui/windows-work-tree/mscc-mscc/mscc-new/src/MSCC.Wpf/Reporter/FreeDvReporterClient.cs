using System.Collections.ObjectModel;
using System.Globalization;
using System.Net.WebSockets;
using System.Text;
using System.Text.Json;
using System.Windows;
using CommunityToolkit.Mvvm.ComponentModel;

namespace MSCC.Wpf.Reporter;

/// <summary>
/// One station on FreeDV Reporter (qso.freedv.org), as the server describes it.
/// Changed on the UI thread only.
/// </summary>
public partial class FreeDvStation : ObservableObject
{
    public string Sid { get; init; } = "";

    [ObservableProperty] private string _callsign = "";
    [ObservableProperty] private string _grid = "";
    [ObservableProperty] private string _version = "";
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(FrequencyText))]
    private long _freqHz;
    [ObservableProperty] private string _mode = "";
    [ObservableProperty] private bool _transmitting;
    [ObservableProperty] private string _lastTx = "";
    [ObservableProperty] private string _heard = "";
    [ObservableProperty] private string _heardSnr = "";
    [ObservableProperty] private string _lastUpdate = "";
    /// <summary>The station's own status text ("Msg" in freedv-gui), one line (2026-12-23).</summary>
    [ObservableProperty] private string _message = "";

    /// <summary>Our own callsign (upper case, from the Callsign box): our row is highlighted (2026-12-10).</summary>
    public static string MyCall { get; set; } = "";

    /// <summary>This row is our own station (same callsign as the Callsign box).</summary>
    [ObservableProperty] private bool _isMine;

    partial void OnCallsignChanged(string value) => IsMine = IsMyCall(value);

    internal static bool IsMyCall(string? call) =>
        MyCall.Length > 0 && string.Equals((call ?? "").Trim(), MyCall, StringComparison.OrdinalIgnoreCase);

    /// <summary>Dial frequency in MHz, "14.2360".</summary>
    public string FrequencyText => FreqHz > 0 ? (FreqHz / 1e6).ToString("0.0000", CultureInfo.InvariantCulture) : "";
}

/// <summary>
/// Minimal FreeDV Reporter client (Ron 2026-12-07). Same protocol as freedv-gui
/// (freedv-backend src/reporting/FreeDVReporter.cpp, protocol 2): socket.io v4 over a plain
/// WebSocket to qso.freedv.org. Reports our frequency, transmit on/off and receive SNR when
/// <see cref="Report"/> is on; always keeps the station list for the viewer window.
/// Also our own status text ("Msg", 2026-12-23). No chat or QSY requests.
/// </summary>
public sealed class FreeDvReporterClient : IDisposable
{
    private const string Host = "qso.freedv.org";
    private const int ProtocolVersion = 2;

    private readonly Action<string> _log;
    private readonly SemaphoreSlim _sendLock = new(1, 1);
    private readonly object _gate = new();

    private CancellationTokenSource? _cts;
    private Task? _loop;
    private ClientWebSocket? _ws;
    private volatile bool _nsConnected;

    // Wanted state (set from the UI thread through Configure).
    private bool _wantConnect;
    private bool _report;
    private string _callsign = "";
    private string _grid = "";
    private string _version = "";
    private bool _refused;          // server refused our reporting: view only until settings change

    // Our last reported values (sent again after a reconnect).
    private long _freqHz;
    private string _txMode = "RADEV2";
    private bool _tx;
    private string _message = "";

    /// <summary>Stations by socket id; UI thread only.</summary>
    private readonly Dictionary<string, FreeDvStation> _bySid = new();

    public ObservableCollection<FreeDvStation> Stations { get; } = new();

    /// <summary>"Connected - reporting", "Connected - viewing", "Connecting...", "Off".</summary>
    public string Status { get; private set; } = "Off";
    public event Action? StatusChanged;

    public FreeDvReporterClient(Action<string> log) => _log = log;

    /// <summary>True when connected and allowed to report (not refused).</summary>
    public bool Reporting => _nsConnected && _report && !_refused;

    /// <summary>
    /// Call often (UI thread). connect = window open or reporting; report = send our station.
    /// A change of report / callsign / grid reconnects (the server reads them only at connect).
    /// </summary>
    public void Configure(bool connect, bool report, string callsign, string grid, string version)
    {
        callsign = callsign.Trim().ToUpperInvariant();
        grid = grid.Trim();
        if (callsign != FreeDvStation.MyCall)
        {
            // Our row highlight follows the Callsign box (UI thread: called from the UI timer).
            FreeDvStation.MyCall = callsign;
            foreach (var s in Stations) s.IsMine = FreeDvStation.IsMyCall(s.Callsign);
        }
        if (report && (callsign.Length == 0 || grid.Length == 0)) report = false;

        bool authChanged = report != _report || callsign != _callsign || grid != _grid;
        if (authChanged) _refused = false;
        _report = report; _callsign = callsign; _grid = grid; _version = version;

        if (!connect)
        {
            if (_wantConnect) { _wantConnect = false; StopLoop(); }
            return;
        }
        if (!_wantConnect) { _wantConnect = true; StartLoop(); return; }
        if (authChanged) { StopLoop(); StartLoop(); }
    }

    /// <summary>Our dial frequency (Hz). Sent at once if it changed.</summary>
    public void SetFrequency(long hz)
    {
        if (hz == _freqHz) return;
        _freqHz = hz;
        if (Reporting) _ = EmitAsync("freq_change", new { freq = hz });
    }

    /// <summary>Our transmit state and mode. Sent at once if it changed.</summary>
    public void SetTransmit(string mode, bool tx)
    {
        if (mode == _txMode && tx == _tx) return;
        _txMode = mode; _tx = tx;
        if (Reporting) _ = EmitAsync("tx_report", new { mode, transmitting = tx });
    }

    /// <summary>Our status text ("Msg" column at the other stations). Sent at once if it changed;
    /// "" clears it. Kept and sent again after a reconnect, as freedv-gui does.</summary>
    public void SetMessage(string message)
    {
        message = CleanMessage(message);
        if (message == _message) return;
        _message = message;
        if (Reporting) _ = EmitAsync("message_update", new { message });
    }

    /// <summary>One line, no control characters.</summary>
    public static string CleanMessage(string? s)
    {
        if (string.IsNullOrWhiteSpace(s)) return "";
        var sb = new StringBuilder(s.Length);
        foreach (char c in s) sb.Append(char.IsControl(c) ? ' ' : c);
        return sb.ToString().Trim();
    }

    /// <summary>Receive report. RADE: callsign "" = "receiving something" (as freedv-gui).</summary>
    public void SendReceive(string callsign, string mode, int snr)
    {
        if (Reporting) _ = EmitAsync("rx_report", new { callsign, mode, snr });
    }

    // ── connection loop ─────────────────────────────────────────────────────

    private void StartLoop()
    {
        var cts = new CancellationTokenSource();
        _cts = cts;
        _loop = Task.Run(() => RunAsync(cts.Token));
    }

    private void StopLoop()
    {
        try { _cts?.Cancel(); } catch { /* ignore */ }
        _cts = null;
        _nsConnected = false;
        SetStatus("Off");
        OnUi(ClearStations);
    }

    private async Task RunAsync(CancellationToken ct)
    {
        int delaySec = 5;
        while (!ct.IsCancellationRequested)
        {
            try
            {
                SetStatus("Connecting...");
                await RunOnceAsync(ct).ConfigureAwait(false);
                delaySec = 5;
            }
            catch (OperationCanceledException) when (ct.IsCancellationRequested) { break; }
            catch (Exception ex)
            {
                _log($" FreeDV Reporter: {ex.Message}");
            }
            if (ct.IsCancellationRequested) break;
            _nsConnected = false;
            OnUi(ClearStations);
            SetStatus($"Not connected - retry in {delaySec} s");
            try { await Task.Delay(delaySec * 1000, ct).ConfigureAwait(false); }
            catch (OperationCanceledException) { break; }
            delaySec = Math.Min(delaySec * 2, 60);
        }
    }

    private async Task RunOnceAsync(CancellationToken ct)
    {
        using var ws = new ClientWebSocket();
        ws.Options.KeepAliveInterval = TimeSpan.Zero; // engine.io has its own ping
        _ws = ws;
        try
        {
            await ws.ConnectAsync(new Uri($"ws://{Host}/socket.io/?EIO=4&transport=websocket"), ct).ConfigureAwait(false);

            // Namespace open with our auth, straight away (as freedv-gui does on open).
            bool reportNow = _report && !_refused;
            object auth = reportNow
                ? new
                {
                    role = "report",
                    callsign = _callsign,
                    grid_square = _grid,
                    version = _version,
                    rx_only = false,
                    os = "Windows",
                    protocol_version = ProtocolVersion,
                }
                : new { role = "view", protocol_version = ProtocolVersion };
            await SendRawAsync("40" + JsonSerializer.Serialize(auth), ct).ConfigureAwait(false);

            int pingTimeoutMs = 45000;
            var buf = new byte[16384];
            var sb = new StringBuilder();
            while (!ct.IsCancellationRequested && ws.State == WebSocketState.Open)
            {
                sb.Clear();
                WebSocketReceiveResult r;
                using (var to = CancellationTokenSource.CreateLinkedTokenSource(ct))
                {
                    to.CancelAfter(pingTimeoutMs);
                    do
                    {
                        try { r = await ws.ReceiveAsync(buf, to.Token).ConfigureAwait(false); }
                        catch (OperationCanceledException) when (!ct.IsCancellationRequested)
                        {
                            throw new Exception("no ping from the server, reconnecting");
                        }
                        if (r.MessageType == WebSocketMessageType.Close)
                            throw new Exception("server closed the connection");
                        sb.Append(Encoding.UTF8.GetString(buf, 0, r.Count));
                    } while (!r.EndOfMessage);
                }

                string msg = sb.ToString();
                if (msg.Length == 0) continue;
                switch (msg[0])
                {
                    case '0': // engine.io open: ping timing
                        try
                        {
                            using var d = JsonDocument.Parse(msg.AsMemory(1));
                            int iv = d.RootElement.TryGetProperty("pingInterval", out var a) ? a.GetInt32() : 25000;
                            int tmo = d.RootElement.TryGetProperty("pingTimeout", out var b) ? b.GetInt32() : 20000;
                            pingTimeoutMs = Math.Clamp(iv + tmo + 5000, 10000, 300000);
                        }
                        catch { /* keep default */ }
                        break;
                    case '2': // ping -> pong
                        await SendRawAsync("3", ct).ConfigureAwait(false);
                        break;
                    case '1': // engine.io close
                        throw new Exception("server closed the session");
                    case '4':
                        HandleSocketIo(msg.Substring(1), reportNow);
                        break;
                }
            }
        }
        finally
        {
            if (ReferenceEquals(_ws, ws))
            {
                _ws = null;
                _nsConnected = false;
            }
            if (ws.State == WebSocketState.Open)
            {
                try
                {
                    using var t = new CancellationTokenSource(1000);
                    await ws.CloseOutputAsync(WebSocketCloseStatus.NormalClosure, "", t.Token).ConfigureAwait(false);
                }
                catch { /* ignore */ }
            }
        }
    }

    private void HandleSocketIo(string m, bool reportNow)
    {
        if (m.Length == 0) return;
        switch (m[0])
        {
            case '0': // namespace connected (sid)
                _log($" FreeDV Reporter: connected ({(reportNow ? "reporting as " + _callsign : "viewing")})");
                break;
            case '1': // disconnected by the server; with a reason = refused
            case '4': // connect error = refused
                string reason = m.Length > 1 ? m.Substring(1) : "";
                if (reportNow && (m[0] == '4' || reason.Length > 0))
                {
                    _refused = true;
                    _log($" FreeDV Reporter refused reporting for {_callsign}: {reason}; viewing only");
                }
                throw new Exception("disconnected by the server");
            case '2': // event
                JsonElement root;
                try
                {
                    using var d = JsonDocument.Parse(m.AsMemory(1));
                    root = d.RootElement.Clone();
                }
                catch { return; }
                if (root.ValueKind != JsonValueKind.Array || root.GetArrayLength() == 0) return;
                string name = root[0].GetString() ?? "";
                JsonElement args = root.GetArrayLength() > 1 ? root[1] : default;
                if (name == "connection_successful")
                {
                    _nsConnected = true;
                    SetStatus(reportNow ? $"Connected - reporting as {_callsign}" : "Connected - viewing");
                    if (reportNow)
                    {
                        _ = EmitAsync("freq_change", new { freq = _freqHz });
                        _ = EmitAsync("tx_report", new { mode = _txMode, transmitting = _tx });
                        if (_message.Length > 0)
                            _ = EmitAsync("message_update", new { message = _message });
                    }
                }
                var wsNow = _ws;
                OnUi(() => { if (wsNow != null && ReferenceEquals(_ws, wsNow)) HandleEvent(name, args); });
                break;
        }
    }

    private Task EmitAsync(string name, object data)
    {
        string json = JsonSerializer.Serialize(new object[] { name, data });
        return SendRawAsync("42" + json, CancellationToken.None);
    }

    private async Task SendRawAsync(string text, CancellationToken ct)
    {
        var ws = _ws;
        if (ws == null || ws.State != WebSocketState.Open) return;
        await _sendLock.WaitAsync(ct).ConfigureAwait(false);
        try
        {
            await ws.SendAsync(Encoding.UTF8.GetBytes(text), WebSocketMessageType.Text, true, ct).ConfigureAwait(false);
        }
        catch (Exception ex) when (ex is not OperationCanceledException)
        {
            _log($" FreeDV Reporter send: {ex.Message}");
        }
        finally { _sendLock.Release(); }
    }

    // ── station list (UI thread) ────────────────────────────────────────────

    private void HandleEvent(string name, JsonElement a)
    {
        if (name == "bulk_update")
        {
            if (a.ValueKind != JsonValueKind.Array) return;
            foreach (var item in a.EnumerateArray())
                if (item.ValueKind == JsonValueKind.Array && item.GetArrayLength() > 0)
                    HandleEvent(item[0].GetString() ?? "", item.GetArrayLength() > 1 ? item[1] : default);
            return;
        }
        if (a.ValueKind != JsonValueKind.Object) return;
        string sid = Str(a, "sid");
        if (sid.Length == 0) return;

        if (name == "remove_connection")
        {
            if (_bySid.Remove(sid, out var gone)) Stations.Remove(gone);
            return;
        }
        if (name is not ("new_connection" or "freq_change" or "tx_report" or "rx_report" or "message_update")) return;

        if (!_bySid.TryGetValue(sid, out var st))
        {
            st = new FreeDvStation { Sid = sid };
            _bySid[sid] = st;
            Stations.Add(st);
        }
        string upd = TimeText(Str(a, "last_update"));
        if (upd.Length > 0) st.LastUpdate = upd;

        switch (name)
        {
            case "new_connection":
                st.Callsign = Str(a, "callsign");
                st.Grid = Str(a, "grid_square");
                st.Version = Str(a, "version");
                break;
            case "freq_change":
                if (a.TryGetProperty("freq", out var f) && f.TryGetInt64(out long hz)) st.FreqHz = hz;
                if (st.Callsign.Length == 0) st.Callsign = Str(a, "callsign");
                if (st.Grid.Length == 0) st.Grid = Str(a, "grid_square");
                break;
            case "tx_report":
                st.Mode = Str(a, "mode");
                st.Transmitting = a.TryGetProperty("transmitting", out var t) && t.ValueKind == JsonValueKind.True;
                string lastTx = TimeText(Str(a, "last_tx"));
                if (lastTx.Length > 0) st.LastTx = lastTx;
                break;
            case "message_update":
                st.Message = CleanMessage(Str(a, "message"));
                break;
            case "rx_report":
                string heard = Str(a, "callsign");
                st.Heard = heard.Length > 0 ? heard : "?";
                if (a.TryGetProperty("snr", out var s) && s.ValueKind == JsonValueKind.Number)
                    st.HeardSnr = s.GetDouble().ToString("0", CultureInfo.InvariantCulture);
                break;
        }
    }

    private void ClearStations()
    {
        _bySid.Clear();
        Stations.Clear();
    }

    private static string Str(JsonElement o, string key) =>
        o.TryGetProperty(key, out var v) && v.ValueKind == JsonValueKind.String ? v.GetString() ?? "" : "";

    /// <summary>Server time (ISO, UTC) -> local "HH:mm".</summary>
    private static string TimeText(string iso)
    {
        if (iso.Length == 0) return "";
        return DateTime.TryParse(iso, CultureInfo.InvariantCulture, DateTimeStyles.AdjustToUniversal | DateTimeStyles.AssumeUniversal, out var utc)
            ? utc.ToLocalTime().ToString("HH:mm", CultureInfo.InvariantCulture)
            : "";
    }

    private void SetStatus(string s)
    {
        Status = s;
        OnUi(() => StatusChanged?.Invoke());
    }

    private static void OnUi(Action a)
    {
        var d = Application.Current?.Dispatcher;
        if (d == null) return;
        if (d.CheckAccess()) a();
        else d.BeginInvoke(a);
    }

    public void Dispose()
    {
        _wantConnect = false;
        try { _cts?.Cancel(); } catch { /* ignore */ }
        _cts = null;
    }
}
