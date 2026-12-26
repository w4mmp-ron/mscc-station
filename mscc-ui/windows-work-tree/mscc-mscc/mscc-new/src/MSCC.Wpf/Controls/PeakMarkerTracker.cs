using System;

namespace MSCC.Wpf.Controls;

/// <summary>
/// Peak marker search (S/W PEAK MARKER). The marker is anchored to the signal that was right-clicked
/// and only follows the peak close to that anchor. Before 12.25 each redraw searched +/-1.8 kHz from
/// the last peak, so the marker walked from signal to signal (AF5Z, 2026-12-25).
/// </summary>
public static class PeakMarkerTracker
{
    /// <summary>A right-click searches this far either side of the pointer.</summary>
    public const double ClickPixels = 10.0;

    /// <summary>A right-click this close to the marker removes it.</summary>
    public const double RemovePixels = 8.0;

    /// <summary>Redraws look for the peak this far either side of the anchor.</summary>
    public const double TrackHz = 100.0;

    /// <summary>
    /// Strongest bin within halfHz of a frequency offset (from the data centre), or -1 when the
    /// offset is outside the data. peakOffsetHz is the offset of that bin.
    /// </summary>
    public static int FindPeak(float[] data, int spanHz, double offsetHz, double halfHz, out double peakOffsetHz)
    {
        peakOffsetHz = offsetHz;
        int n = data.Length;
        if (n < 2 || spanHz <= 0) return -1;

        double frac = 0.5 + offsetHz / spanHz;
        if (frac < 0.0 || frac > 1.0) return -1;

        int center = Math.Clamp((int)Math.Floor(frac * n + 0.5), 0, n - 1);
        int half = Math.Max(1, (int)Math.Round(halfHz * n / spanHz));
        int lo = Math.Max(0, center - half);
        int hi = Math.Min(n - 1, center + half);
        int best = center;
        for (int i = lo; i <= hi; i++)
            if (data[i] > data[best]) best = i;

        peakOffsetHz = ((double)best / n - 0.5) * spanHz;
        return best;
    }
}
