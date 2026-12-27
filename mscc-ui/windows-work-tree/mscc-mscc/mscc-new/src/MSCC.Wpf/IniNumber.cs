using System.Globalization;

namespace MSCC.Wpf;

/// <summary>Decimal numbers in the settings files: always a point, whatever Windows uses.</summary>
public static class IniNumber
{
    public static string OneDecimal(double value) => value.ToString("0.0", CultureInfo.InvariantCulture);

    /// <summary>Reads "3.5", and "3,5" as saved by clients before 12.27.6 on a PC with a decimal comma.</summary>
    public static bool TryParse(string text, out double value) =>
        double.TryParse(text.Trim().Replace(',', '.'), NumberStyles.Float, CultureInfo.InvariantCulture, out value);
}
