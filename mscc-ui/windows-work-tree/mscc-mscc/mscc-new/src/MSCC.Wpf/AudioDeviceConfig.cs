using MSCC.Core.Services;
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using NAudio.Wave;

namespace MSCC.Wpf;

/// <summary>
/// Enumerate Windows MME devices (NAudio) and read/write Multus audio INI files
/// the same way mscc-init does (substring match in PortAudio / sdrcore).
/// Files under %LocalAppData%\MSCC-NET9\:
///   operator-speaker.ini, operator-microphone.ini,
///   digital-speaker.ini, digital-microphone.ini
/// Content is the full MME device name as listed (Windows cuts MME names at 31 characters, the
/// same name PortAudio MME gives the servers), used with strstr on PA names. Before 12.15.4 only the
/// text before the first '(' was saved ("Speakers"): with two "Speakers (...)" devices the servers
/// took the last one (AF5Z 12-15-2026: Virtual Desktop Audio). Old short names still work and are
/// upgraded at start when they fit exactly one device (<see cref="UpgradeShortNames"/>).
/// </summary>
public static class AudioDeviceConfig
{
    public const string OperatorSpeakerFile = "operator-speaker.ini";
    public const string OperatorMicFile = "operator-microphone.ini";
    public const string DigitalSpeakerFile = "digital-speaker.ini";
    public const string DigitalMicFile = "digital-microphone.ini";

    public static string ConfigDirectory =>
        Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "MSCC-NET9");

    public sealed class DeviceChoice
    {
        /// <summary>Full MME product name as shown in the list.</summary>
        public string DisplayName { get; init; } = "";

        /// <summary>Text written to INI: the full device name (since 12.15.4).</summary>
        public string MatchKey { get; init; } = "";

        /// <summary>Mic list (trans matches the start of the name) or speaker list (recv: anywhere).</summary>
        public bool IsInput { get; init; }

        public override string ToString() => DisplayName;
    }

    public sealed class Settings
    {
        public string OperatorSpeaker { get; set; } = "";
        public string OperatorMic { get; set; } = "";
        public string DigitalSpeaker { get; set; } = "";
        public string DigitalMic { get; set; } = "";
    }

    /// <summary>Radio I/Q device. Servers match "Multus"; Pulse names use "Proficio". Do not filter on "Line".</summary>
    private static bool IsRadioIqDevice(string name) =>
        name.Contains("Multus", StringComparison.OrdinalIgnoreCase) ||
        name.Contains("Proficio", StringComparison.OrdinalIgnoreCase);

    public static IReadOnlyList<DeviceChoice> GetOutputDevices()
    {
        var list = new List<DeviceChoice>();
        try
        {
            int n = WaveOut.DeviceCount;
            for (int i = 0; i < n; i++)
            {
                var caps = WaveOut.GetCapabilities(i);
                string name = caps.ProductName?.Trim() ?? $"Output {i}";
                if (IsRadioIqDevice(name))
                    continue;
                list.Add(new DeviceChoice
                {
                    DisplayName = name,
                    MatchKey = name,
                });
            }
        }
        catch
        {
            // empty list
        }
        return list;
    }

    public static IReadOnlyList<DeviceChoice> GetInputDevices()
    {
        var list = new List<DeviceChoice>();
        try
        {
            int n = WaveIn.DeviceCount;
            for (int i = 0; i < n; i++)
            {
                var caps = WaveIn.GetCapabilities(i);
                string name = caps.ProductName?.Trim() ?? $"Input {i}";
                if (IsRadioIqDevice(name))
                    continue;
                list.Add(new DeviceChoice
                {
                    DisplayName = name,
                    MatchKey = name,
                    IsInput = true,
                });
            }
        }
        catch
        {
            // empty list
        }
        return list;
    }

    /// <summary>mscc-init: strtok(name, "(") — keep text before first parenthesis, trim.</summary>
    public static string ToMatchKey(string fullName)
    {
        if (string.IsNullOrWhiteSpace(fullName))
            return "";
        int paren = fullName.IndexOf('(');
        string key = paren >= 0 ? fullName[..paren] : fullName;
        return key.TrimEnd();
    }

    public static Settings Load()
    {
        return new Settings
        {
            OperatorSpeaker = ReadIni(OperatorSpeakerFile),
            OperatorMic = ReadIni(OperatorMicFile),
            DigitalSpeaker = ReadIni(DigitalSpeakerFile),
            DigitalMic = ReadIni(DigitalMicFile),
        };
    }

    public static bool Save(Settings s)
    {
        try
        {
            Directory.CreateDirectory(ConfigDirectory);
            WriteIni(OperatorSpeakerFile, s.OperatorSpeaker);
            WriteIni(OperatorMicFile, s.OperatorMic);
            WriteIni(DigitalSpeakerFile, s.DigitalSpeaker);
            WriteIni(DigitalMicFile, s.DigitalMic);
            return true;
        }
        catch
        {
            return false;
        }
    }

    public static string ReadIni(string fileName)
    {
        try
        {
            string path = Path.Combine(ConfigDirectory, fileName);
            if (!File.Exists(path))
                return "";
            string line = File.ReadAllText(path);
            // Servers use fgets + strstr: strip CR/LF or match never finds the device.
            return line.TrimEnd('\r', '\n');
        }
        catch
        {
            return "";
        }
    }

    public static void WriteIni(string fileName, string matchKey)
    {
        string path = Path.Combine(ConfigDirectory, fileName);
        // mscc-init writes the short name ONLY (no trailing newline).
        // sdrcore fgets() keeps '\n' in the buffer and strstr()'s it against PortAudio
        // names — a trailing newline makes match fail → "No output device found".
        string text = (matchKey ?? "").TrimEnd('\r', '\n', ' ', '\t');
        // No trailing space: a full name must match up to its last character (MME names are cut
        // at 31 characters and the servers do not trim trailing spaces).
        ConfigFile.WriteNow(path, text);
    }

    /// <summary>
    /// Pick list index matching a saved INI key. Returns -1 when nothing is saved or no match
    /// (UI should stay blank so first-run users must choose explicitly — do not default to index 0).
    /// </summary>
    public static int FindBestIndex(IReadOnlyList<DeviceChoice> devices, string savedKey)
    {
        if (devices.Count == 0)
            return -1;
        string want = (savedKey ?? "").Trim();
        if (string.IsNullOrEmpty(want))
            return -1;

        // Exact full name (saved since 12.15.4)
        for (int i = 0; i < devices.Count; i++)
        {
            if (string.Equals(devices[i].DisplayName.Trim(), want, StringComparison.OrdinalIgnoreCase))
                return i;
        }
        // A saved name that fits more than one device: the servers would take the last one, which may
        // be the wrong one. Show nothing selected so the user chooses.
        if (CountServerMatches(devices, want) > 1)
            return -1;
        // Exact short name (saved before 12.15.4: text before '(')
        for (int i = 0; i < devices.Count; i++)
        {
            string key = ToMatchKey(devices[i].DisplayName);
            if (string.Equals(key, want, StringComparison.OrdinalIgnoreCase))
                return i;
        }
        // Prefix / contains — same idea as PortAudio strstr on device name
        for (int i = 0; i < devices.Count; i++)
        {
            string key = ToMatchKey(devices[i].DisplayName);
            string display = devices[i].DisplayName;
            if (display.StartsWith(want, StringComparison.OrdinalIgnoreCase) ||
                display.Contains(want, StringComparison.OrdinalIgnoreCase) ||
                (!string.IsNullOrEmpty(key) && want.StartsWith(key, StringComparison.OrdinalIgnoreCase)))
                return i;
        }
        return -1;
    }

    /// <summary>True if saved INI key matches a currently enumerated device (for setup gate).</summary>
    public static bool SavedKeyMatchesDevice(string savedKey, IReadOnlyList<DeviceChoice> devices) =>
        FindBestIndex(devices, savedKey) >= 0;

    /// <summary>
    /// True if the server would take this device for the key (case-sensitive, last match wins):
    /// recv (speakers) strstr anywhere in the MME name; trans (mics, since 3.173) only at its start.
    /// </summary>
    public static bool ServerMatches(DeviceChoice d, string key) =>
        d.IsInput ? d.DisplayName.StartsWith(key, StringComparison.Ordinal)
                  : d.DisplayName.Contains(key, StringComparison.Ordinal);

    /// <summary>How many listed devices the servers would match with this key.</summary>
    public static int CountServerMatches(IReadOnlyList<DeviceChoice> devices, string savedKey)
    {
        string want = (savedKey ?? "").Trim();
        if (want.Length == 0) return 0;
        return devices.Count(d => ServerMatches(d, want));
    }

    /// <summary>True when the saved name fits more than one device (servers may pick the wrong one).</summary>
    public static bool SavedKeyIsAmbiguous(string savedKey, IReadOnlyList<DeviceChoice> devices) =>
        CountServerMatches(devices, savedKey) > 1;

    /// <summary>
    /// At start: replace an old short name (before 12.15.4) with the full name when it fits exactly
    /// one device. A name that fits several is left alone (Setup needed asks the user to choose).
    /// Returns one log line per file looked at.
    /// </summary>
    public static List<string> UpgradeShortNames()
    {
        var log = new List<string>();
        IReadOnlyList<DeviceChoice> outs, ins;
        try { outs = GetOutputDevices(); ins = GetInputDevices(); }
        catch { return log; }
        foreach (var (file, devs) in new[] { (OperatorSpeakerFile, outs), (OperatorMicFile, ins),
                                             (DigitalSpeakerFile, outs), (DigitalMicFile, ins) })
        {
            string key = ReadIni(file).Trim();
            if (key.Length == 0) continue;
            var hits = devs.Where(d => ServerMatches(d, key)).ToList();
            bool full = devs.Any(d => string.Equals(d.DisplayName, key, StringComparison.Ordinal));
            if (hits.Count == 1 && !full)
            {
                try
                {
                    WriteIni(file, hits[0].DisplayName);
                    log.Add($"Audio device: {file} '{key}' -> '{hits[0].DisplayName}' (full name)");
                }
                catch (Exception ex) { log.Add($"Audio device: {file} upgrade failed: {ex.Message}"); }
            }
            else if (hits.Count > 1)
                log.Add($"Audio device: {file} '{key}' fits {hits.Count} devices ({string.Join(" | ", hits.Select(h => h.DisplayName))}): choose one in Settings -> Audio");
            else
                log.Add($"Audio device: {file} '{key}' fits {hits.Count} device(s)");
        }
        return log;
    }
}
