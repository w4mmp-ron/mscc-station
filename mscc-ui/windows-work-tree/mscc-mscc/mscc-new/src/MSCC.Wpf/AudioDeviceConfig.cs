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
public static partial class AudioDeviceConfig
{
    public const string OperatorSpeakerFile = "operator-speaker.ini";
    public const string OperatorMicFile = "operator-microphone.ini";
    public const string DigitalSpeakerFile = "digital-speaker.ini";
    public const string DigitalMicFile = "digital-microphone.ini";

    public static string ConfigDirectory =>
        Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "MSCC-NET9");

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
