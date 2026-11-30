using System.Globalization;

namespace MSCC.Avalonia.Services;

/// <summary>
/// Once-per-connect startup tune. Pure: no UI, no files, no OS-specific types.
/// The view-model sends 0xB6, 0xB7, and 0xD0 / 0xD1 / 0xDB from the result.
/// </summary>
public static class StartupTune
{
    public const long PersonalitySplitHz = 1_800_000;

    public readonly record struct Request(
        bool Connected,
        bool ModelKnown,
        bool AlreadySent,
        bool Geminus,
        long ActiveFreqHz,
        string? CurrentMode,
        long LastLfFreq,
        long LastHfFreq,
        long DefaultLastLfFreq,
        long DefaultLastHfFreq,
        string? LastLfMode,
        string? LastHfMode);

    public readonly record struct Target(
        bool Send,
        long FrequencyHz,
        string Mode,
        bool Retuned);

    /// <summary>
    /// Geminus: freq &gt;= 1.8 MHz is illegal. Proficio: freq &gt; 0 and &lt; 1.8 MHz is illegal.
    /// Idle 0 is legal for both and must not be sent.
    /// </summary>
    public static bool IsIllegal(bool geminus, long freqHz)
    {
        if (geminus)
            return freqHz >= PersonalitySplitHz;
        return freqHz > 0 && freqHz < PersonalitySplitHz;
    }

    /// <summary>Illegal freq becomes LAST_LF / LAST_HF, or the ship default when that store is empty.</summary>
    public static long LegalFrequency(
        bool geminus,
        long freqHz,
        long lastLfFreq,
        long lastHfFreq,
        long defaultLastLfFreq,
        long defaultLastHfFreq)
    {
        if (!IsIllegal(geminus, freqHz))
            return freqHz;
        long stored = geminus ? lastLfFreq : lastHfFreq;
        long fallback = geminus ? defaultLastLfFreq : defaultLastHfFreq;
        return stored > 0 ? stored : fallback;
    }

    /// <summary>
    /// Send once when connected, the FW model is known, and the active VFO is &gt; 0.
    /// A legal frequency is kept. <paramref name="request"/> AlreadySent blocks a repeat.
    /// </summary>
    public static Target Resolve(Request request)
    {
        if (!request.Connected || !request.ModelKnown || request.AlreadySent || request.ActiveFreqHz <= 0)
            return new Target(false, 0, "", false);

        long freq = LegalFrequency(
            request.Geminus,
            request.ActiveFreqHz,
            request.LastLfFreq,
            request.LastHfFreq,
            request.DefaultLastLfFreq,
            request.DefaultLastHfFreq);
        bool retuned = freq != request.ActiveFreqHz;
        string mode = (request.CurrentMode ?? "").Trim();
        if (retuned)
        {
            string personality = (request.Geminus ? request.LastLfMode : request.LastHfMode) ?? "";
            personality = personality.Trim();
            if (personality.Length > 0)
                mode = personality;
        }

        if (mode.Length == 0)
            mode = "USB";

        return new Target(true, freq, mode, retuned);
    }

    /// <summary>Same rule as SelectBandAsync: send filters only when a stored index exists.</summary>
    public static bool HasStoredFilters(int lowCut, int highCut, int cwFilter) =>
        lowCut >= 0 || highCut >= 0 || cwFilter >= 0;

    public static (int Low, int High, int Cw) FilterIndices(
        int lastLow, int lastHigh, int lastCw,
        int currentLow, int currentHigh, int currentCw)
    {
        int lo = lastLow >= 0 ? lastLow : currentLow;
        int hi = lastHigh >= 0 ? lastHigh : currentHigh;
        int cw = lastCw >= 0 ? lastCw : currentCw;
        return (lo, hi, cw);
    }

    public static string LogLine(long frequencyHz, string mode) =>
        "Startup tune sent: " + frequencyHz.ToString(CultureInfo.InvariantCulture) + " " + mode + " (connect)";
}
