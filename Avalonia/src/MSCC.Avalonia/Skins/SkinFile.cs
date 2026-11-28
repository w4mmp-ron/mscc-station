using System.Globalization;
using Avalonia.Media;
using MSCC.Avalonia.Services;

namespace MSCC.Avalonia.Skins;

/// <summary>One plain-text .skin file per custom skin, next to the ini.</summary>
public static class SkinFile
{
    private static readonly string[] BuiltInNames = { "Steel", "Classic", "Dark", "Olive" };

    public static string Folder =>
        Path.Combine(ClientSettingsStore.ConfigBase, "MSCC-Avalonia", "skins");

    public static bool IsBuiltInName(string? name)
    {
        string trimmed = (name ?? "").Trim();
        foreach (string built in BuiltInNames)
        {
            if (string.Equals(built, trimmed, StringComparison.OrdinalIgnoreCase))
                return true;
        }
        return false;
    }

    public static string BuiltInCanonical(string? name)
    {
        string trimmed = (name ?? "").Trim();
        foreach (string built in BuiltInNames)
        {
            if (string.Equals(built, trimmed, StringComparison.OrdinalIgnoreCase))
                return built;
        }
        return trimmed;
    }

    /// <summary>File stem: keep letters, digits, space, underscore, and hyphen. Empty is rejected.</summary>
    public static string? SanitizeStem(string? name)
    {
        string raw = (name ?? "").Trim();
        if (raw.Length > 32)
            raw = raw[..32];
        var chars = new char[raw.Length];
        for (int i = 0; i < raw.Length; i++)
        {
            char c = raw[i];
            bool ok = c is (>= 'A' and <= 'Z') or (>= 'a' and <= 'z') or (>= '0' and <= '9') or ' ' or '_' or '-';
            chars[i] = ok ? c : '_';
        }
        string stem = new string(chars).Trim();
        if (stem.Length > 32)
            stem = stem[..32].Trim();
        return stem.Length == 0 ? null : stem;
    }

    public static IReadOnlyList<Skin> LoadAll()
    {
        var found = new List<(string File, Skin Skin)>();
        try
        {
            if (!Directory.Exists(Folder))
                return Array.Empty<Skin>();
            foreach (string path in Directory.GetFiles(Folder, "*.skin").OrderBy(p => Path.GetFileName(p), StringComparer.OrdinalIgnoreCase))
            {
                try
                {
                    var skin = ReadOne(path);
                    if (skin == null || IsBuiltInName(skin.Name))
                        continue;
                    if (found.Any(f => string.Equals(f.Skin.Name, skin.Name, StringComparison.OrdinalIgnoreCase)))
                        continue;
                    found.Add((path, skin));
                }
                catch
                {
                    // A bad file is skipped. The editor still opens.
                }
            }
        }
        catch
        {
            return Array.Empty<Skin>();
        }

        return found
            .Select(f => f.Skin)
            .OrderBy(s => s.Name, StringComparer.OrdinalIgnoreCase)
            .ToList();
    }

    public static bool TrySave(Skin skin, out string? error)
    {
        error = null;
        string? tmp = null;
        try
        {
            string? stem = SanitizeStem(skin.Name);
            if (stem == null)
            {
                error = "Pick a name.";
                return false;
            }
            if (IsBuiltInName(skin.Name))
            {
                error = $"\"{BuiltInCanonical(skin.Name)}\" is a built-in name. Pick another.";
                return false;
            }

            Directory.CreateDirectory(Folder);
            string path = Path.Combine(Folder, stem + ".skin");
            tmp = path + ".tmp";
            File.WriteAllText(tmp, Format(skin));
            File.Move(tmp, path, overwrite: true);
            tmp = null;
            RemoveOtherFilesWithSameName(path, skin.Name);
            return true;
        }
        catch (Exception ex)
        {
            error = OneLine(ex.Message);
            if (tmp != null)
            {
                try { File.Delete(tmp); } catch { /* leave nothing behind */ }
            }
            return false;
        }
    }

    private static void RemoveOtherFilesWithSameName(string keptPath, string name)
    {
        try
        {
            foreach (string path in Directory.GetFiles(Folder, "*.skin"))
            {
                if (string.Equals(path, keptPath, StringComparison.OrdinalIgnoreCase))
                    continue;
                var other = ReadOne(path);
                if (other != null && string.Equals(other.Name, name, StringComparison.OrdinalIgnoreCase))
                    File.Delete(path);
            }
        }
        catch
        {
            // The new file is already in place.
        }
    }

    private static Skin? ReadOne(string path)
    {
        string fileStem = Path.GetFileNameWithoutExtension(path);
        string name = fileStem;
        Color face = Skin.Hex("3E4A58");
        Color text = Skin.Hex("EEF2F6");
        Color button = Skin.Hex("1C1F24");
        int backlight = 100;
        bool sawName = false;

        foreach (string raw in File.ReadAllLines(path))
        {
            string line = raw.Trim();
            if (line.Length == 0 || line[0] == '#')
                continue;
            int eq = line.IndexOf('=');
            if (eq <= 0)
                continue;
            string key = line[..eq].Trim();
            string val = line[(eq + 1)..].Trim();
            if (key.Equals("NAME", StringComparison.OrdinalIgnoreCase))
            {
                string n = val.Replace("\r", "").Replace("\n", "").Trim();
                if (n.Length > 32)
                    n = n[..32].Trim();
                if (n.Length > 0)
                {
                    name = n;
                    sawName = true;
                }
            }
            else if (key.Equals("FACE", StringComparison.OrdinalIgnoreCase))
            {
                if (TryHex(val, out var c))
                    face = c;
            }
            else if (key.Equals("TEXT", StringComparison.OrdinalIgnoreCase))
            {
                if (TryHex(val, out var c))
                    text = c;
            }
            else if (key.Equals("BUTTON", StringComparison.OrdinalIgnoreCase))
            {
                if (TryHex(val, out var c))
                    button = c;
            }
            else if (key.Equals("BACKLIGHT_PERCENT", StringComparison.OrdinalIgnoreCase))
            {
                if (int.TryParse(val, NumberStyles.Integer, CultureInfo.InvariantCulture, out int p))
                    backlight = p;
            }
            // TAG and unknown keys are ignored. Custom skins are Low CPU.
        }

        if (!sawName)
            name = fileStem.Trim();
        if (name.Length > 32)
            name = name[..32].Trim();
        if (name.Length == 0)
            return null;
        return SkinDerive.FromRoles(name, face, text, button, backlight);
    }

    private static string Format(Skin skin)
    {
        int bl = skin.BacklightPercent ?? 100;
        return string.Join("\n", new[]
        {
            "# MSCC Avalonia skin",
            "NAME=" + skin.Name.Trim(),
            "TAG=LowCPU",
            "FACE=" + Hex(skin.RoleFace),
            "TEXT=" + Hex(skin.RoleText),
            "BUTTON=" + Hex(skin.RoleButton),
            "BACKLIGHT_PERCENT=" + bl.ToString(CultureInfo.InvariantCulture),
            "",
        });
    }

    public static string Hex(Color c) => $"#{c.R:X2}{c.G:X2}{c.B:X2}";

    public static bool TryHex(string? text, out Color color)
    {
        color = default;
        string hex = (text ?? "").Trim();
        if (hex.StartsWith('#'))
            hex = hex[1..];
        if (hex.Length != 6)
            return false;
        try
        {
            color = Skin.Hex(hex);
            return true;
        }
        catch (FormatException)
        {
            return false;
        }
    }

    private static string OneLine(string message)
    {
        string line = message.Replace("\r", " ").Replace("\n", " ").Trim();
        return line.Length == 0 ? "Could not save the skin." : line;
    }
}
