using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using MSCC.Core.Services;

namespace MSCC.Wpf;

/// <summary>
/// Settings → Reset configuration: settings back to the installed defaults, everything the operator made
/// is kept (Ron 2026-12-27): favorites, band stacks, skins, remote audio setups, calibration and its
/// status lamps, recordings, logs, backups. All subfolders are left alone: none holds plain settings.
/// </summary>
public static class ConfigReset
{
    private static readonly string[] KeptFiles =
    {
        "MSCC_Favorites.ini",
        "MSCC_LastUsed.ini",        // band stacks and last frequency per band
        "MSCC_LastUsed_VFOB.ini",
        "MSCC_RemoteSetups.ini",
        "amp-cal-status.ini",       // AMP CAL lamps
        "client-settings.ini",      // QRP CAL lamps
        "amplifier_cal.ini",
        "iq.ini", "recv-iq.ini", "freq_cal.ini", "power_cal.ini",
    };

    /// <summary>Per-band display levels stored beside the band stacks: these are settings.</summary>
    private static readonly string[] BandDisplayKeys = { "_SW_BASELINE", "_WF_HIGH", "_WF_LOW", "_WF_GAIN", "_WF_ZERO" };

    public static bool IsKept(string fileName) =>
        KeptFiles.Contains(fileName, StringComparer.OrdinalIgnoreCase) ||
        fileName.Contains(".bak", StringComparison.OrdinalIgnoreCase);

    /// <summary>Returns the files that could not be reset. From here on this MSCC saves no settings.</summary>
    public static List<string> Run(string configDir, string templateDir)
    {
        Directory.CreateDirectory(configDir);
        ConfigFile.Flush();   // the kept files get their last changes
        string lastUsed = Path.Combine(configDir, "MSCC_LastUsed.ini");
        if (File.Exists(lastUsed))
        {
            var lines = ConfigFile.ReadLines(lastUsed);
            if (lines.RemoveAll(IsBandDisplayLine) > 0)
                ConfigFile.WriteNow(lastUsed, lines);
        }
        ConfigFile.StopWrites();

        var failed = new List<string>();
        foreach (string file in Directory.GetFiles(configDir))
        {
            if (IsKept(Path.GetFileName(file))) continue;
            try { File.Delete(file); }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException) { failed.Add(Path.GetFileName(file)); }
        }

        if (!Directory.Exists(templateDir)) return failed;
        foreach (string src in Directory.GetFiles(templateDir))
        {
            string name = Path.GetFileName(src);
            if (IsKept(name)) continue;   // never put a template over a kept file
            try { File.Copy(src, Path.Combine(configDir, name), overwrite: true); }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                if (!failed.Contains(name)) failed.Add(name);
            }
        }
        return failed;
    }

    private static bool IsBandDisplayLine(string line)
    {
        int eq = line.IndexOf('=');
        string key = eq < 0 ? "" : line[..eq].Trim();
        return BandDisplayKeys.Any(k => key.EndsWith(k, StringComparison.OrdinalIgnoreCase));
    }
}
