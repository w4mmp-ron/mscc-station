using System;
using System.Collections.Generic;
using System.Linq;

namespace MSCC.Wpf;

/// <summary>Finding a saved device name in the device list. No sound card code here: tested in MSCC.Tests.</summary>
public static partial class AudioDeviceConfig
{
    private const int MmeNameLength = 31;

    public sealed class DeviceChoice
    {
        /// <summary>Full MME product name as shown in the list.</summary>
        public string DisplayName { get; init; } = "";

        /// <summary>Text written to INI: the full device name (since 12.15.4).</summary>
        public string MatchKey { get; init; } = "";

        /// <summary>Mic list (trans matches the start of the name) or speaker list (recv: anywhere).</summary>
        public bool IsInput { get; init; }

        /// <summary>The saved device, not usable now (see <see cref="SavedButNotListed"/>).</summary>
        public bool IsMissing { get; init; }

        public override string ToString() => DisplayName;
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
            // Or a saved name longer than Windows lists it (MME names are cut at 31 characters). Not
            // just the same text before '(': "Speakers (USB)" unplugged is not "Speakers (Realtek)".
            string display = devices[i].DisplayName;
            if (display.Contains(want, StringComparison.OrdinalIgnoreCase) ||
                (display.Length >= MmeNameLength && want.StartsWith(display, StringComparison.OrdinalIgnoreCase)))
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
    /// List entry for a saved name that can't be selected now: the device is unplugged, or the name fits
    /// several devices. It keeps the saved name, so choosing another device does not erase this one.
    /// Null when nothing is saved or the device is there.
    /// </summary>
    public static DeviceChoice? SavedButNotListed(IReadOnlyList<DeviceChoice> devices, string savedKey)
    {
        string want = (savedKey ?? "").Trim();
        if (want.Length == 0 || FindBestIndex(devices, want) >= 0) return null;
        return new DeviceChoice
        {
            DisplayName = want + (CountServerMatches(devices, want) > 1 ? " (several: choose one)" : " (not connected)"),
            MatchKey = want,
            IsMissing = true,
        };
    }
}
