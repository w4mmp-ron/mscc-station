using System.Globalization;
using MSCC.Wpf;
using Xunit;

namespace MSCC.Tests;

public class SettingsValueTests
{
    private static List<AudioDeviceConfig.DeviceChoice> Devices(params string[] names) =>
        names.Select(n => new AudioDeviceConfig.DeviceChoice { DisplayName = n, MatchKey = n }).ToList();

    [Fact]
    public void Unplugged_device_keeps_its_saved_name()
    {
        var devs = Devices("Speakers (Realtek Audio)", "Line 1 (Virtual Audio Cable)");
        // Same text before '(' used to select the Realtek, and saving then replaced the USB headset.
        Assert.Equal(-1, AudioDeviceConfig.FindBestIndex(devs, "Speakers (USB Headset)"));
        var item = AudioDeviceConfig.SavedButNotListed(devs, "Speakers (USB Headset)")!;
        Assert.Equal("Speakers (USB Headset)", item.MatchKey);
        Assert.Equal("Speakers (USB Headset) (not connected)", item.DisplayName);
        Assert.NotNull(AudioDeviceConfig.SavedButNotListed(Devices(), "Speakers (USB Headset)"));
    }

    [Fact]
    public void Listed_or_never_chosen_device_gets_no_extra_entry()
    {
        var devs = Devices("Speakers (Realtek Audio)", "Headset (USB)");
        Assert.Null(AudioDeviceConfig.SavedButNotListed(devs, "Headset (USB)"));
        Assert.Null(AudioDeviceConfig.SavedButNotListed(devs, "Headset"));     // short name from before 12.15.4
        Assert.Null(AudioDeviceConfig.SavedButNotListed(devs, ""));
        Assert.Equal(1, AudioDeviceConfig.FindBestIndex(devs, "Headset"));
    }

    [Fact]
    public void Name_cut_by_Windows_at_31_characters_is_still_found()
    {
        string full = "Speakers (High Definition Audio Device)", cut = full[..31];
        Assert.Equal(0, AudioDeviceConfig.FindBestIndex(Devices(cut), full));
    }

    [Fact]
    public void Short_name_that_fits_two_devices_is_kept_for_the_user_to_choose()
    {
        var item = AudioDeviceConfig.SavedButNotListed(Devices("Speakers (A)", "Speakers (B)"), "Speakers")!;
        Assert.Equal("Speakers", item.MatchKey);
        Assert.Contains("choose one", item.DisplayName);
    }

    [Theory]
    [InlineData("en-US")]
    [InlineData("de-DE")]
    public void Decimals_survive_a_PC_with_a_decimal_comma(string culture)
    {
        var before = CultureInfo.CurrentCulture;
        CultureInfo.CurrentCulture = new CultureInfo(culture);
        try
        {
            Assert.Equal("-3.5", IniNumber.OneDecimal(-3.5));
            Assert.True(IniNumber.TryParse(IniNumber.OneDecimal(-3.5), out double v));
            Assert.Equal(-3.5, v);
            Assert.True(IniNumber.TryParse("3,5", out v));   // saved by an older client
            Assert.Equal(3.5, v);
            Assert.False(IniNumber.TryParse("abc", out _));
        }
        finally { CultureInfo.CurrentCulture = before; }
    }
}
