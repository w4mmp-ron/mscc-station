namespace MSCC.Core.Services;

/// <summary>
/// What the WWV clock on the MAIN tab shows, from the server's 0x5C (once a second), after the label "WWV":
/// "WWV AM REQUIRED" for 0 (not in AM on a WWV frequency) or after 5 seconds without a message, "SEARCHING..." for 1,
/// else the UTC time received from WWV.
/// </summary>
public sealed class WwvClock
{
    private const long TimeoutMs = 5000;
    private uint _value;
    private long _at;

    /// <param name="nowMs">Environment.TickCount64: not the PC clock, which may be set while MSCC runs.</param>
    public void Report(uint value, long nowMs) { _value = value; _at = nowMs; }

    public void Clear() => _value = 0;

    public (string Time, string Date) At(long nowMs)
    {
        if (_value == 0 || nowMs - _at > TimeoutMs) return ("WWV AM REQUIRED", "");
        if (_value == 1) return ("SEARCHING...", "");
        DateTime t = DateTime.UnixEpoch.AddSeconds(_value);
        var c = System.Globalization.CultureInfo.InvariantCulture;
        return (t.ToString("HH:mm:ss", c), t.ToString("dd.MM.yy", c));
    }

    /// <summary>Milliseconds from now to just after the next full second, for a clock that changes on the second.</summary>
    public static int MsToNextSecond(DateTime now) => 1000 - now.Millisecond + 5;
}
