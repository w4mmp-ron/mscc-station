using System.Text.RegularExpressions;

namespace MSCC.Wpf.Reporter;

/// <summary>QRZ.com page address for a station in the FreeDV Reporter list (Ron 2026-12-24).
/// The callsign comes from the internet, so only text shaped like a callsign is used.</summary>
public static class QrzLink
{
    // Prefix, digit, suffix ending in a letter: W4MMP, 2E0ABC, 3DA0RU, VK100ARI.
    private static readonly Regex Call = new(@"\A(?=[0-9]{0,2}[A-Z])[A-Z0-9]{1,3}[0-9][A-Z0-9]{0,5}[A-Z]\z", RegexOptions.CultureInvariant);

    /// <summary>The page address, or null when there is no callsign in the text.
    /// Portable parts are dropped: W4MMP/P, VE3/W4MMP and W4MMP-1 all give W4MMP.</summary>
    public static string? For(string? callsign)
    {
        string best = "";
        foreach (string part in (callsign ?? "").ToUpperInvariant().Split('/', '-', ' '))
            if (part.Length > best.Length && Call.IsMatch(part)) best = part;
        return best.Length == 0 ? null : "https://www.qrz.com/db/" + best;
    }
}
