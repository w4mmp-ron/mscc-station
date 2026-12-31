using System.IO;

namespace MSCC.Wpf;

/// <summary>The MSCC for Windows manual: the PDF the installer puts next to the client (Docs folder, same
/// version as the client), or the newest one on GitHub when that file is not there.</summary>
public static class ManualFile
{
    public const string FileName = "MSCC-WPF-Manual.pdf";
    public const string WebPage = "https://github.com/w4mmp-ron/mscc-station/blob/main/docs/manuals/" + FileName;

    public static string LocalPath(string programFolder) => Path.Combine(programFolder, "Docs", FileName);

    /// <summary>What to open: the installed file, else the web page.</summary>
    public static string Target(string programFolder)
    {
        string file = LocalPath(programFolder);
        return File.Exists(file) ? file : WebPage;
    }
}
