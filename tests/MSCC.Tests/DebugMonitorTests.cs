using MSCC.Core.Logging;
using Xunit;

namespace MSCC.Tests;

public class DebugMonitorTests
{
    [Theory]
    [InlineData(" Stop: skipping (connect-only session \u2014 Launch Servers was off)", " Stop: skipping (connect-only session - Launch Servers was off)")]
    [InlineData("AMP_B20=1 \u2192 IsCalibrated=True", "AMP_B20=1 -> IsCalibrated=True")]
    [InlineData("a \u2194 b \u2190 c \u22123 dB \u2013 wait\u2026 \u00B7 \u2022", "a <-> b <- c -3 dB - wait... - -")]
    [InlineData("plain text", "plain text")]
    [InlineData("L\u00E4rm-Kopfh\u00F6rer \u2192 48 kHz", "L\u00E4rm-Kopfh\u00F6rer -> 48 kHz")]   // letters in names stay
    public void Special_characters_become_plain(string text, string expected) => Assert.Equal(expected, DebugMonitor.Plain(text));

    [Fact]
    public void A_log_message_is_written_plain()
    {
        var lines = new List<string>();
        void Add(string s) { lock (lines) lines.Add(s); }
        DebugMonitor.LogMessage += Add;
        try { DebugMonitor.MonitorTextBoxText(" plain-check \u2014 a \u2192 b"); }
        finally { DebugMonitor.LogMessage -= Add; }
        lock (lines) Assert.Contains(lines, l => l.EndsWith(" plain-check - a -> b"));
    }
}
