using System.Runtime.Versioning;
using System.Text;

namespace MSCC.Avalonia.Services;

/// <summary>
/// Writes SWR_METER, SWR_METER_TO_GUI, and SWR_METER_IP into the server mscc.ini.
/// Other lines, including SWR_METER_PORT, stay as they are. SWR_METER= does not match the longer keys.
/// </summary>
[SupportedOSPlatform("windows")]
public static class WindowsSwrIniSync
{
    private static readonly UTF8Encoding Utf8NoBom = new(encoderShouldEmitUTF8Identifier: false);

    /// <summary>
    /// Set SWR_METER from <paramref name="swrEnabled"/>, SWR_METER_TO_GUI=1, and
    /// SWR_METER_IP to <paramref name="meterIp"/> (empty writes SWR_METER_IP=; so ms-sdr accepts any source).
    /// Does nothing when mscc.ini is missing. Never throws.
    /// </summary>
    public static bool Apply(bool swrEnabled, string? meterIp, out string message)
    {
        message = "";
        string? tmp = null;
        try
        {
            string path = Path.Combine(WindowsCommPortConfig.ConfigDirectory, "mscc.ini");
            if (!File.Exists(path))
            {
                message = "SWR meter: mscc.ini does not exist; not created.";
                return false;
            }

            byte[] original = File.ReadAllBytes(path);
            bool hadBom = original.Length >= 3
                && original[0] == 0xEF && original[1] == 0xBB && original[2] == 0xBF;
            string text = hadBom
                ? Utf8NoBom.GetString(original, 3, original.Length - 3)
                : Utf8NoBom.GetString(original);

            string meterValue = swrEnabled ? "SWR_METER=1;" : "SWR_METER=0;";
            const string guiValue = "SWR_METER_TO_GUI=1;";
            string ipValue = "SWR_METER_IP=" + SanitizeMeterIp(meterIp) + ";";
            string summary = meterValue + " " + guiValue + " " + ipValue;
            var lines = SplitLines(text);
            bool sawMeter = false;
            bool sawGui = false;
            bool sawIp = false;
            for (int i = 0; i < lines.Count; i++)
            {
                string content = lines[i].Text;
                if (content.StartsWith("SWR_METER_TO_GUI=", StringComparison.Ordinal))
                {
                    sawGui = true;
                    if (!string.Equals(content, guiValue, StringComparison.Ordinal))
                        lines[i] = lines[i] with { Text = guiValue };
                }
                else if (content.StartsWith("SWR_METER_IP=", StringComparison.Ordinal))
                {
                    sawIp = true;
                    if (!string.Equals(content, ipValue, StringComparison.Ordinal))
                        lines[i] = lines[i] with { Text = ipValue };
                }
                else if (content.StartsWith("SWR_METER=", StringComparison.Ordinal))
                {
                    sawMeter = true;
                    if (!string.Equals(content, meterValue, StringComparison.Ordinal))
                        lines[i] = lines[i] with { Text = meterValue };
                }
            }

            string newEnding = "\r\n";
            if (!sawMeter)
                lines.Add(new IniLine(meterValue, newEnding));
            if (!sawGui)
                lines.Add(new IniLine(guiValue, newEnding));
            if (!sawIp)
                lines.Add(new IniLine(ipValue, newEnding));

            string updated = JoinLines(lines);
            if (string.Equals(updated, text, StringComparison.Ordinal))
            {
                message = "SWR meter: mscc.ini already " + summary;
                return true;
            }

            tmp = path + ".mscc-swr-tmp";
            byte[] body = Utf8NoBom.GetBytes(updated);
            if (hadBom)
            {
                var withBom = new byte[body.Length + 3];
                withBom[0] = 0xEF;
                withBom[1] = 0xBB;
                withBom[2] = 0xBF;
                Buffer.BlockCopy(body, 0, withBom, 3, body.Length);
                body = withBom;
            }
            File.WriteAllBytes(tmp, body);
            File.Replace(tmp, path, null);
            tmp = null;
            message = "SWR meter: wrote mscc.ini " + summary;
            return true;
        }
        catch (Exception ex)
        {
            message = "SWR meter: mscc.ini not written: " + ex.Message;
            return false;
        }
        finally
        {
            if (tmp != null)
            {
                try { File.Delete(tmp); } catch { /* leave the real ini alone */ }
            }
        }
    }

    private static string SanitizeMeterIp(string? meterIp)
    {
        if (string.IsNullOrWhiteSpace(meterIp))
            return "";
        var sb = new StringBuilder(meterIp.Trim().Length);
        foreach (char c in meterIp.Trim())
        {
            if (c == ';' || c == '\r' || c == '\n')
                continue;
            sb.Append(c);
        }
        return sb.ToString();
    }

    private readonly record struct IniLine(string Text, string Ending);

    private static List<IniLine> SplitLines(string text)
    {
        var lines = new List<IniLine>();
        int i = 0;
        while (i < text.Length)
        {
            int start = i;
            while (i < text.Length && text[i] != '\n' && text[i] != '\r')
                i++;
            string content = text.Substring(start, i - start);
            string ending = "";
            if (i < text.Length && text[i] == '\r')
            {
                ending = "\r";
                i++;
            }
            if (i < text.Length && text[i] == '\n')
            {
                ending += "\n";
                i++;
            }
            lines.Add(new IniLine(content, ending));
        }
        return lines;
    }

    private static string JoinLines(List<IniLine> lines)
    {
        var sb = new StringBuilder();
        for (int i = 0; i < lines.Count; i++)
        {
            // A last line with no newline still gets the new keys on the next line.
            if (i > 0 && lines[i - 1].Ending.Length == 0)
                sb.Append("\r\n");
            sb.Append(lines[i].Text);
            sb.Append(lines[i].Ending);
        }
        return sb.ToString();
    }
}
