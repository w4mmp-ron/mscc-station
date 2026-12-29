namespace MSCC.Core.Services;

/// <summary>
/// Log lines for the WWV time from the server (0x5C, once a second): only when there is a time,
/// one line for the first and then one a minute. Nothing for 0 (off) and 1 (searching).
/// </summary>
public sealed class WwvTimeLog
{
    private uint _last;

    /// <summary>Text for the log, or null when there is nothing new to write.</summary>
    public string? Next(uint value, DateTime pcUtc)
    {
        uint last = _last;
        _last = value;
        if (value <= 1 || (last > 1 && value / 60 == last / 60))
            return null;
        DateTime wwv = DateTime.UnixEpoch.AddSeconds(value);
        return FormattableString.Invariant(
            $" WWV time: {wwv:yyyy-MM-dd HH:mm:ss} UTC (PC clock {(pcUtc - wwv).TotalSeconds:+0.0;-0.0;0.0} s)");
    }
}
