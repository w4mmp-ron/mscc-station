using MSCC.Core.Services;
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;

namespace MSCC.Wpf.RemoteAudio;

/// <summary>
/// One named Remote window setup (Ron 2026-12-02 plan, built 2026-12-04): the path
/// (Phones / Digital), play + mic device names, Remote window play + mic volume, mute
/// and the playback EQ (Phones only). Client only, never sent to the servers.
/// </summary>
public sealed class RemoteAudioSetup
{
    public string Name { get; set; } = "";
    public bool Digital { get; set; }
    /// <summary>RADE voice on (Digital path only); stored as PATH "R" (V2) or "R1" (V1).</summary>
    public bool Rade { get; set; }
    /// <summary>RADE V1 instead of V2 (2026-12-07); PATH "R1".</summary>
    public bool RadeV1 { get; set; }
    public string PlayDevice { get; set; } = "";
    public string MicDevice { get; set; } = "";
    public int PlayVolume { get; set; } = 80;
    public int MicVolume { get; set; } = 80;
    public bool Mute { get; set; }
    public bool EqOn { get; set; }
    public float EqLow { get; set; }
    public float EqMid { get; set; }
    public float EqHigh { get; set; }
    /// <summary>RADE mic TX EQ (2026-12-15), RADE setups only; false = setup saved before it (keep the current Mic EQ).</summary>
    public bool HasTxEq { get; set; }
    public bool TxEqOn { get; set; }
    public float TxEqLow { get; set; }
    public float TxEqMid { get; set; }
    public float TxEqHigh { get; set; }
    /// <summary>RADE mic AGC (2026-12-23), RADE setups only; false = setup saved before it (keep the current choice).</summary>
    public bool HasTxAgc { get; set; }
    public bool TxAgcOn { get; set; }

    public override string ToString() => Name;

    /// <summary>This setup is for the path (and RADE version) running now.</summary>
    public bool Fits(bool digital, bool rade, bool radeV1) =>
        Digital == digital && (!digital || Rade == rade) && (!(digital && rade) || RadeV1 == radeV1);

    /// <summary>The first of the given names whose setup fits what runs now; null = none, show no name.</summary>
    public static RemoteAudioSetup? Find(List<RemoteAudioSetup> setups, bool digital, bool rade, bool radeV1, params string?[] names)
    {
        foreach (string? name in names)
        {
            if (string.IsNullOrWhiteSpace(name)) continue;
            var s = setups.Find(x => string.Equals(x.Name, name, StringComparison.OrdinalIgnoreCase));
            if (s != null && s.Fits(digital, rade, radeV1)) return s;
        }
        return null;
    }
}

/// <summary>
/// %LocalAppData%\MSCC-NET9\MSCC_RemoteSetups.ini, one setup per line:
/// NAME|PATH(P/D)|PLAY|MIC|PLAYVOL|MICVOL|MUTE|EQ|EQLOW|EQMID|EQHIGH[|TXEQ|TXEQLOW|TXEQMID|TXEQHIGH[|TXAGC]], plus LAST=name.
/// No file yet: today's Phones and Digital devices become the first two setups.
/// </summary>
public static class RemoteAudioSetupStore
{
    private const char Sep = '|';

    public static string StorePath => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "MSCC-NET9", "MSCC_RemoteSetups.ini");

    public static List<RemoteAudioSetup> Load(out string last)
    {
        last = "";
        var list = new List<RemoteAudioSetup>();
        if (!ConfigFile.Exists(StorePath))
        {
            list.Add(FromCurrent("Phones", digital: false));
            list.Add(FromCurrent("Digital", digital: true));
            last = SpectrumWaterfallSettings.RemoteDigital ? "Digital" : "Phones";
            Save(list, last);
            return list;
        }

        foreach (string raw in ConfigFile.ReadLines(StorePath))
        {
            string line = raw.Trim();
            if (line.Length == 0 || line.StartsWith('#') || line.StartsWith(';'))
                continue;
            if (line.StartsWith("LAST=", StringComparison.OrdinalIgnoreCase))
            {
                last = line[5..].Trim();
                continue;
            }
            string[] p = line.Split(Sep);
            if (p.Length < 11 || p[0].Trim().Length == 0)
                continue;
            list.Add(new RemoteAudioSetup
            {
                Name = p[0].Trim(),
                Digital = p[1].Trim().Equals("D", StringComparison.OrdinalIgnoreCase)
                       || p[1].Trim().StartsWith("R", StringComparison.OrdinalIgnoreCase),
                Rade = p[1].Trim().StartsWith("R", StringComparison.OrdinalIgnoreCase),
                RadeV1 = p[1].Trim().Equals("R1", StringComparison.OrdinalIgnoreCase),
                PlayDevice = p[2].Trim(),
                MicDevice = p[3].Trim(),
                PlayVolume = Int(p[4], 80),
                MicVolume = Int(p[5], 80),
                Mute = p[6].Trim() == "1",
                EqOn = p[7].Trim() == "1",
                EqLow = Flt(p[8]),
                EqMid = Flt(p[9]),
                EqHigh = Flt(p[10]),
                HasTxEq = p.Length >= 15,
                TxEqOn = p.Length >= 15 && p[11].Trim() == "1",
                TxEqLow = p.Length >= 15 ? Flt(p[12]) : 0f,
                TxEqMid = p.Length >= 15 ? Flt(p[13]) : 0f,
                TxEqHigh = p.Length >= 15 ? Flt(p[14]) : 0f,
                HasTxAgc = p.Length >= 16,
                TxAgcOn = p.Length >= 16 && p[15].Trim() == "1",
            });
        }
        return list;
    }

    public static void Save(IEnumerable<RemoteAudioSetup> setups, string last)
    {
        string? dir = Path.GetDirectoryName(StorePath);
        if (!string.IsNullOrEmpty(dir))
            Directory.CreateDirectory(dir);
        var lines = new List<string>
        {
            "# MSCC Remote window audio setups (client only)",
            "# NAME|PATH(P/D/R/R1 = Phones / Digital / Digital + RADE V2 / Digital + RADE V1)|PLAY|MIC|PLAYVOL|MICVOL|MUTE|EQ|EQLOW|EQMID|EQHIGH|TXEQ|TXEQLOW|TXEQMID|TXEQHIGH|TXAGC (TXEQ* = RADE mic EQ, TXAGC = RADE mic AGC, RADE setups only)",
            "LAST=" + Clean(last),
        };
        foreach (var s in setups)
        {
            if (string.IsNullOrWhiteSpace(s.Name))
                continue;
            string tx = s.Digital && s.Rade && s.HasTxEq
                ? string.Join(Sep, "", s.TxEqOn ? "1" : "0",
                    s.TxEqLow.ToString(CultureInfo.InvariantCulture),
                    s.TxEqMid.ToString(CultureInfo.InvariantCulture),
                    s.TxEqHigh.ToString(CultureInfo.InvariantCulture))
                  + (s.HasTxAgc ? Sep + (s.TxAgcOn ? "1" : "0") : "")
                : "";
            lines.Add(string.Join(Sep,
                Clean(s.Name), s.Digital ? (s.Rade ? (s.RadeV1 ? "R1" : "R") : "D") : "P", Clean(s.PlayDevice), Clean(s.MicDevice),
                Math.Clamp(s.PlayVolume, 0, 100).ToString(CultureInfo.InvariantCulture),
                Math.Clamp(s.MicVolume, 0, 100).ToString(CultureInfo.InvariantCulture),
                s.Mute ? "1" : "0", s.EqOn ? "1" : "0",
                s.EqLow.ToString(CultureInfo.InvariantCulture),
                s.EqMid.ToString(CultureInfo.InvariantCulture),
                s.EqHigh.ToString(CultureInfo.InvariantCulture)) + tx);
        }
        ConfigFile.WriteNow(StorePath, lines);
    }

    /// <summary>A setup made from the saved Remote settings for one path.</summary>
    public static RemoteAudioSetup FromCurrent(string name, bool digital) => new()
    {
        Name = name,
        Digital = digital,
        PlayDevice = digital ? SpectrumWaterfallSettings.RemoteDigiPlayDeviceName ?? ""
                             : SpectrumWaterfallSettings.RemotePlayDeviceName ?? "",
        MicDevice = digital ? SpectrumWaterfallSettings.RemoteDigiMicDeviceName ?? ""
                            : SpectrumWaterfallSettings.RemoteMicDeviceName ?? "",
        PlayVolume = SpectrumWaterfallSettings.RemotePlayVolume,
        MicVolume = digital ? SpectrumWaterfallSettings.RemoteDigitalMicVolume
                            : SpectrumWaterfallSettings.RemoteMicVolume,
        Mute = SpectrumWaterfallSettings.RemotePlayMute,
        EqOn = !digital && SpectrumWaterfallSettings.RemoteEqEnabled,
        EqLow = digital ? 0 : SpectrumWaterfallSettings.RemoteEqLowDb,
        EqMid = digital ? 0 : SpectrumWaterfallSettings.RemoteEqMidDb,
        EqHigh = digital ? 0 : SpectrumWaterfallSettings.RemoteEqHighDb,
    };

    private static string Clean(string? s)
        => (s ?? "").Replace("|", "/").Replace("\r", " ").Replace("\n", " ").Trim();

    private static int Int(string s, int fallback)
        => int.TryParse(s.Trim(), NumberStyles.Integer, CultureInfo.InvariantCulture, out int v) ? Math.Clamp(v, 0, 100) : fallback;

    private static float Flt(string s)
        => float.TryParse(s.Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out float v) ? Math.Clamp(v, -12f, 12f) : 0f;
}
