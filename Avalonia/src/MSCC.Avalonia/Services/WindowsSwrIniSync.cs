using System.Runtime.Versioning;
using System.Text;

namespace MSCC.Avalonia.Services;

/// <summary>
/// Writes SWR_METER and SWR_METER_TO_GUI into the server mscc.ini before this client
/// launches ms-sdr. Other lines, including SWR_METER_PORT and SWR_METER_IP, stay as they are.
/// </summary>
[SupportedOSPlatform("windows")]
public static class WindowsSwrIniSync
{
    private static readonly UTF8Encoding Utf8NoBom = new(encoderShouldEmitUTF8Identifier: false);

    /// <summary>
    /// Set SWR_METER from <paramref name="swrEnabled"/> and SWR_METER_TO_GUI=1.
    /// Does nothing when mscc.ini is missing. Never throws.
    /// </summary>
    public static bool Apply(bool swrEnabled, out string message)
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
            var lines = SplitLines(text);
            bool sawMeter = false;
            bool sawGui = false;
            for (int i = 0; i < lines.Count; i++)
            {
                string content = lines[i].Text;
                if (content.StartsWith("SWR_METER_TO_GUI=", StringComparison.Ordinal))
                {
                    sawGui = true;
                    if (!string.Equals(content, guiValue, StringComparison.Ordinal))
                        lines[i] = lines[i] with { Text = guiValue };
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

            string updated = JoinLines(lines);
            if (string.Equals(updated, text, StringComparison.Ordinal))
            {
                message = "SWR meter: mscc.ini already " + meterValue + " " + guiValue;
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
            message = "SWR meter: wrote mscc.ini " + meterValue + " " + guiValue;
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
