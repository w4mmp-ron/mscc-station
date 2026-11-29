using System.Windows.Media;

namespace MSCC.Wpf.Skins;

/// <summary>One built-in faceplate. Colors are the §4 roles. Overrides replace a derived brush.</summary>
public sealed class Skin
{
    public required string Name { get; init; }
    public required string Tag { get; init; }
    public required Color FaceTop { get; init; }
    public required Color FaceMid { get; init; }
    public required Color FaceBottom { get; init; }
    public byte SheenAlpha { get; init; }
    public byte VignetteAlpha { get; init; }
    public required Color Etch { get; init; }
    public required Color EtchLight { get; init; }
    public required Color Text { get; init; }
    public required Color HeadingShadow { get; init; }
    public required Color Warn { get; init; }
    public required Color Ok { get; init; }
    public required Color BarTop { get; init; }
    public required Color BarMid { get; init; }
    public required Color BarBottom { get; init; }
    public required Color BarText { get; init; }
    public required Color BarSlotOff { get; init; }
    public required Color WellFill { get; init; }
    public required Color ValueBox { get; init; }
    public required Color ValueBoxBorder { get; init; }

    /// <summary>Exact hover stops (top, mid, bottom). Null uses each bar stop lifted by 0x0E.</summary>
    public Color[]? HoverStops { get; init; }

    /// <summary>Exact pressed stops. Null reverses the bar and darkens each stop by 0x18.</summary>
    public Color[]? PressedStops { get; init; }

    /// <summary>Solid resource key to color. Applied after the derived brushes.</summary>
    public Dictionary<string, Color> Overrides { get; init; } = new();

    /// <summary>True for a skin loaded from a .skin file. Built-ins stay false.</summary>
    public bool IsCustom { get; init; }

    /// <summary>Backlight saved with a custom skin. Null on a built-in.</summary>
    public int? BacklightPercent { get; init; }

    public Color RoleFace => FaceMid;
    public Color RoleText => Text;
    public Color RoleButton => BarMid;

    public static Color Hex(string hex)
    {
        hex = hex.Trim().TrimStart('#');
        if (hex.Length == 6)
            return Color.FromRgb(
                Convert.ToByte(hex[..2], 16),
                Convert.ToByte(hex[2..4], 16),
                Convert.ToByte(hex[4..6], 16));
        if (hex.Length == 8)
            return Color.FromArgb(
                Convert.ToByte(hex[..2], 16),
                Convert.ToByte(hex[2..4], 16),
                Convert.ToByte(hex[4..6], 16),
                Convert.ToByte(hex[6..8], 16));
        throw new FormatException(hex);
    }
}
