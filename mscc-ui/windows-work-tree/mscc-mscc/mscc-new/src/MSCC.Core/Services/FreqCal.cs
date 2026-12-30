using System.Globalization;

namespace MSCC.Core.Services;

/// <summary>FREQ CAL: what the server found (ms-sdr 3.251 Pi / 3.254 Windows and newer) and the texts for it.</summary>
public sealed class FreqCal
{
    public const int Weak = 1, Unsteady = 2, NoAnswer = 3, TooFar = 4;

    /// <summary>Error in Hz; the correction (hundredths of a ppm) that takes it away; dB over the noise; 0 = good.</summary>
    public double? ErrorHz { get; private set; }
    public int? NewPpm { get; private set; }
    public int SignalDb { get; private set; }
    public int? Reason { get; private set; }

    /// <summary>False: an older server, which steps through the frequencies (70 s) and tells only whole Hz.</summary>
    public bool FromNewServer => Reason != null;

    public void Clear() { ErrorHz = null; NewPpm = null; SignalDb = 0; Reason = null; }

    /// <summary>CMD_SERVER_REPORT sub-codes 2-4.</summary>
    public void Report(int sub, int value)
    {
        if (sub == 2) ErrorHz = value / 100.0;
        if (sub == 3) NewPpm = value;
        if (sub == 4) { SignalDb = value & 0xFF; Reason = value >> 8; }
    }

    /// <summary>The correction in use is right: two measurements can differ by 0.02 ppm.</summary>
    public bool AlreadyCorrect(int? ppmInUse) =>
        Reason == 0 && NewPpm is int n && ppmInUse is int p && Math.Abs(n - p) <= 2;

    /// <summary>Between two items on one line of the result.</summary>
    public const string Gap = "   ";

    private static readonly long[] KnownCarriers =
    {
        198_000, 660_000, 880_000,
        2_500_000, 5_000_000, 10_000_000, 15_000_000, 20_000_000, 25_000_000,
        4_996_000, 9_996_000, 14_996_000,
    };

    /// <summary>WWV, RWM and the broadcast stations of the USER button. On anything else the user is asked first.</summary>
    public static bool IsKnownCarrier(long hz) => Array.IndexOf(KnownCarriers, hz) >= 0;

    public static string Ppm(int hundredths) =>
        hundredths == 0 ? "0" : (hundredths / 100.0).ToString("+0.00;-0.00", CultureInfo.InvariantCulture);

    private static string Hz(double hz) => Math.Round(hz, 1).ToString("0.0", CultureInfo.InvariantCulture).Replace("-0.0", "0.0");

    private static string KHz(long hz) => (hz / 1000.0).ToString("0.000", CultureInfo.InvariantCulture) + " kHz";

    public static string StationQuestion(long hz) =>
        $"Is there a steady carrier exactly on {KHz(hz)}?\r\n\r\n" +
        "FREQ CAL corrects the radio to this frequency, so it must be right: a time station, " +
        "a broadcast station you trust, or a signal generator.";

    public string StoreQuestion(long hz, int? nowPpm) =>
        $"The radio is {Hz(ErrorHz ?? 0)} Hz off at {KHz(hz)}.\r\n\r\n" +
        (nowPpm is int p ? $"Correction now: {Ppm(p)} ppm\r\n" : "") +
        $"New correction: {Ppm(NewPpm ?? 0)} ppm\r\n" +
        $"Signal: {SignalDb} dB over the noise\r\n\r\n" +
        "Store the new correction in the radio?";

    public string FailText() => Reason switch
    {
        Weak => "Signal too weak. Try another station or time of day.",
        Unsteady => "No steady carrier here. Try again or use another station.",
        NoAnswer => "No answer from the receiver program (sdrcore-recv).",
        TooFar => $"{Hz(ErrorHz ?? 0)} Hz off is too much for a radio. Is this the right frequency?",
        _ => "",
    };

    /// <summary>What follows AUTO COMPLETED / CHECK COMPLETED: the rest of that line, and the second line.</summary>
    public string Detail(bool auto, int wholeHz, int? ppmInUse)
    {
        double e = ErrorHz ?? wholeHz;
        string hz = ErrorHz != null ? Hz(e) : wholeHz.ToString(CultureInfo.InvariantCulture);
        string text = auto ? $"Was {hz} Hz off, now corrected. Run CHECK."
                           : $"Error now {hz} Hz" + (Math.Abs(e) <= 5 ? " (good)" : "");
        string line2 = ppmInUse is int p ? $"Correction {Ppm(p)} ppm" : "";
        if (FromNewServer) line2 += (line2 == "" ? "" : Gap) + $"Signal {SignalDb} dB over the noise";
        return line2 == "" ? text : text + "\r\n" + line2;
    }
}
