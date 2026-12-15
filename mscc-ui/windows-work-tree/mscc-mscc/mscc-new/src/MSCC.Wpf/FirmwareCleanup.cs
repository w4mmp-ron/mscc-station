using System;
using System.Collections.Generic;
using System.IO;
using MSCC.Core.Logging;

namespace MSCC.Wpf;

/// <summary>
/// Removes old firmware files left by earlier installs (Ron 2026-12-15).
/// The installer only adds and overwrites files, so each release left its old firmware behind.
/// stage.ps1 ships firmware-files.txt (the current firmware files, one relative path per line);
/// at start the client deletes every other .cyacd / .hex / .bin file in the three firmware folders.
/// No list = nothing deleted. Tools, settings and other folders are never touched.
/// </summary>
internal static class FirmwareCleanup
{
    public const string ListFile = "firmware-files.txt";

    // folder under the install dir, file patterns, search subfolders
    private static readonly (string Folder, string[] Patterns, bool Recurse)[] Folders =
    {
        ("PSoC Firmware", new[] { "*.cyacd", "*.hex" }, true),
        ("Black Pill Firmware", new[] { "*.bin" }, false),
        ("Keyer Firmware", new[] { "*.hex" }, false),
    };

    /// <summary>Returns the number of files deleted.</summary>
    public static int Run(string installDir)
    {
        int deleted = 0;
        try
        {
            string listPath = Path.Combine(installDir, ListFile);
            if (!File.Exists(listPath)) return 0;

            var keep = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (string raw in File.ReadAllLines(listPath))
            {
                string line = raw.Trim();
                if (line.Length == 0 || line.StartsWith('#')) continue;
                keep.Add(Path.GetFullPath(Path.Combine(installDir, line)));
            }
            if (keep.Count == 0) return 0;   // empty list: don't wipe everything

            foreach (var (folder, patterns, recurse) in Folders)
            {
                string dir = Path.Combine(installDir, folder);
                if (!Directory.Exists(dir)) continue;
                var option = recurse ? SearchOption.AllDirectories : SearchOption.TopDirectoryOnly;
                foreach (string pattern in patterns)
                {
                    foreach (string file in Directory.GetFiles(dir, pattern, option))
                    {
                        // "*.hex" also matches "*.hexx" on Windows: check the extension exactly
                        if (!string.Equals(Path.GetExtension(file), pattern.Substring(1),
                                StringComparison.OrdinalIgnoreCase)) continue;
                        if (keep.Contains(Path.GetFullPath(file))) continue;
                        try
                        {
                            File.Delete(file);
                            deleted++;
                            DebugMonitor.MonitorTextBoxText($" Firmware cleanup: removed old {Path.GetRelativePath(installDir, file)}");
                        }
                        catch (Exception ex)
                        {
                            DebugMonitor.MonitorTextBoxText($" Firmware cleanup: could not remove {file}: {ex.Message}");
                        }
                    }
                }
            }
        }
        catch (Exception ex)
        {
            DebugMonitor.MonitorTextBoxText($" Firmware cleanup failed: {ex.Message}");
        }
        return deleted;
    }
}
