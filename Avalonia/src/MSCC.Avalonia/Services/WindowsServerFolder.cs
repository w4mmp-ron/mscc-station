namespace MSCC.Avalonia.Services;

/// <summary>
/// Where the Windows server exes live. Beside this program first, then C:\mscc-net9.
/// </summary>
public static class WindowsServerFolder
{
    public const string InstalledFolder = @"C:\mscc-net9";

    public static string? Resolve()
    {
        string beside = AppContext.BaseDirectory;
        if (HasServers(beside))
            return beside;
        if (HasServers(InstalledFolder))
            return InstalledFolder;
        return null;
    }

    private static bool HasServers(string dir)
    {
        if (string.IsNullOrEmpty(dir) || !Directory.Exists(dir))
            return false;
        if (!File.Exists(Path.Combine(dir, "Mscc-trans.exe")))
            return false;
        if (!File.Exists(Path.Combine(dir, "mscc-recv.exe")))
            return false;
        return File.Exists(Path.Combine(dir, "ms-sdr-MKII.exe"))
            || File.Exists(Path.Combine(dir, "ms-sdr-proficio.exe"))
            || File.Exists(Path.Combine(dir, "ms-sdr.exe"));
    }
}
