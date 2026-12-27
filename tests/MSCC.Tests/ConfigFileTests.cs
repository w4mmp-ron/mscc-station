using MSCC.Core.Services;
using MSCC.Wpf;
using Xunit;

namespace MSCC.Tests;

/// <summary>Settings files: saves survive locked files, and Reset configuration. Temp folder only.</summary>
public sealed class ConfigFileTests : IDisposable
{
    private readonly string _dir = Directory.CreateTempSubdirectory("mscc-config-test").FullName;

    public ConfigFileTests() { ConfigFile.DelayMs = 100; ConfigFile.RetryMs = 200; }

    public void Dispose()
    {
        ConfigFile.StopWrites();
        ConfigFile.ResumeWrites();
        Directory.Delete(_dir, true);
    }

    private string At(string name) => Path.Combine(_dir, name);

    [Fact]
    public void Edits_are_readable_at_once_and_written_shortly_after()
    {
        string p = At("a.ini");
        for (int i = 0; i < 50; i++) { int n = i; ConfigFile.Edit(p, l => { l.Clear(); l.Add($"N={n};"); }); }
        Assert.Equal(new[] { "N=49;" }, ConfigFile.ReadLines(p));
        Assert.True(FakeServer.Wait(() => File.Exists(p) && File.ReadAllText(p) == "N=49;" + Environment.NewLine));
        Assert.False(File.Exists(p + ".tmp"));
    }

    [Fact]
    public void A_locked_file_does_not_throw_and_is_saved_when_it_is_free()
    {
        string p = At("a.ini");
        File.WriteAllText(p, "OLD=1;\r\n");
        ConfigFile.ReadLines(p);
        using (new FileStream(p, FileMode.Open, FileAccess.ReadWrite, FileShare.None))
        {
            ConfigFile.Edit(p, l => l.Add("NEW=2;"));
            Assert.False(ConfigFile.Flush());
            Assert.Equal(new[] { "OLD=1;", "NEW=2;" }, ConfigFile.ReadLines(p));
        }
        Assert.True(FakeServer.Wait(() => File.ReadAllLines(p).Length == 2));
        Assert.Equal(new[] { "OLD=1;", "NEW=2;" }, File.ReadAllLines(p));
    }

    [Fact]
    public void An_unreadable_file_is_never_overwritten_with_part_of_the_settings()
    {
        string p = At("never-read.ini");
        File.WriteAllText(p, "OLD=1;\r\n");
        using (new FileStream(p, FileMode.Open, FileAccess.ReadWrite, FileShare.None))
            ConfigFile.Edit(p, l => l.Add("NEW=2;"));
        ConfigFile.Flush();
        Assert.Equal("OLD=1;\r\n", File.ReadAllText(p));
    }

    [Fact]
    public void WriteNow_keeps_the_text_exactly_and_reports_a_locked_file()
    {
        string p = At("operator-speaker.ini");
        ConfigFile.WriteNow(p, "Speakers");              // the servers need no line end and no BOM
        Assert.Equal("Speakers"u8.ToArray(), File.ReadAllBytes(p));
        using (new FileStream(p, FileMode.Open, FileAccess.Read, FileShare.Read))
            Assert.ThrowsAny<Exception>(() => ConfigFile.WriteNow(p, "Other"));
        Assert.Equal("Speakers", File.ReadAllText(p));
    }

    [Fact]
    public void Reset_keeps_what_the_operator_made_and_later_saves_are_ignored()
    {
        string cfg = At("cfg"), tpl = At("tpl");
        Directory.CreateDirectory(Path.Combine(cfg, "skins"));
        Directory.CreateDirectory(Path.Combine(cfg, "rade-tx"));
        Directory.CreateDirectory(tpl);
        string[] kept = { "MSCC_Favorites.ini", "MSCC_RemoteSetups.ini", "amp-cal-status.ini", "client-settings.ini",
            "MSCC_LastUsed_VFOB.ini", "iq.ini", "amplifier_cal.ini", "mscc.ini.bak-1", @"skins\my.skin", @"rade-tx\a.wav" };
        foreach (string k in kept) File.WriteAllText(Path.Combine(cfg, k), "mine");
        string client = Path.Combine(cfg, "MSCC_Client.ini"), last = Path.Combine(cfg, "MSCC_LastUsed.ini");
        File.WriteAllText(client, "OLD=1;");
        File.WriteAllText(Path.Combine(cfg, "cw.ini"), "changed");
        File.WriteAllLines(last, new[] { "40M_FREQ=7074000;", "40M_R2_FREQ=7030000;", "40M_WF_GAIN=90;", "40M_SW_BASELINE=5;" });
        File.WriteAllText(Path.Combine(tpl, "cw.ini"), "default");
        File.WriteAllText(Path.Combine(tpl, "iq.ini"), "template");
        ConfigFile.Edit(last, l => l.Add("20M_FREQ=14074000;"));   // still waiting to be written

        Assert.Empty(ConfigReset.Run(cfg, tpl));
        ConfigFile.Edit(client, l => l.Add("OLD=1;"));             // closing MSCC saves
        ConfigFile.WriteNow(client, "OLD=1;");
        ConfigFile.Flush();

        Assert.False(File.Exists(client));
        Assert.Equal("default", File.ReadAllText(Path.Combine(cfg, "cw.ini")));
        foreach (string k in kept) Assert.Equal("mine", File.ReadAllText(Path.Combine(cfg, k)));
        Assert.Equal(new[] { "40M_FREQ=7074000;", "40M_R2_FREQ=7030000;", "20M_FREQ=14074000;" }, File.ReadAllLines(last));
    }

    [Fact]
    public void Reset_names_a_file_it_could_not_reset()
    {
        string cfg = At("cfg2");
        Directory.CreateDirectory(cfg);
        string p = Path.Combine(cfg, "mscc.ini");
        File.WriteAllText(p, "x");
        using (new FileStream(p, FileMode.Open, FileAccess.Read, FileShare.Read))
            Assert.Equal(new[] { "mscc.ini" }, ConfigReset.Run(cfg, At("no-templates")));
    }
}
