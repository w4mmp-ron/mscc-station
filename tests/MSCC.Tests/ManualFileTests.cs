using MSCC.Wpf;
using Xunit;

namespace MSCC.Tests;

public class ManualFileTests
{
    [Fact]
    public void Installed_manual_first_then_the_web_page()
    {
        string dir = Path.Combine(Path.GetTempPath(), "mscc manual test " + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(Path.Combine(dir, "Docs"));
        try
        {
            Assert.Equal(ManualFile.WebPage, ManualFile.Target(dir));
            string pdf = Path.Combine(dir, "Docs", "MSCC-WPF-Manual.pdf");
            File.WriteAllText(pdf, "x");
            Assert.Equal(pdf, ManualFile.Target(dir));
        }
        finally { Directory.Delete(dir, true); }
    }
}
