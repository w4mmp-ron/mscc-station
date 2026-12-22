namespace MSCC.Wpf.Reporter;

/// <summary>
/// The callsign for the regular FreeDV Reporter receive reports (Ron 2026-12-22: they were always
/// sent without one, so the reporter replaced the decoded call with "?"). As freedv-gui 3.0.0: the
/// station decoded in this over. Kept through sync drops under 2 s; cleared by a longer one, our
/// transmit or a frequency change. V2 only: V1 sends its call at the end, so what follows is a new over.
/// Tick: every 250 ms.
/// </summary>
internal sealed class OverCallsign
{
    private const int GoneTicks = 8;
    private int _noSync;
    private long _freqHz;

    public string Call { get; private set; } = "";

    public void Clear() => Call = "";

    public void Tick(bool sync, bool tx, long freqHz, bool v1, string? heard)
    {
        _noSync = sync ? 0 : _noSync + 1;
        if (_noSync >= GoneTicks || tx || v1 || freqHz != _freqHz) Call = "";
        _freqHz = freqHz;
        if (!string.IsNullOrEmpty(heard) && !tx && !v1 && _noSync < GoneTicks) Call = heard;
    }
}
