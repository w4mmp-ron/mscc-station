using System.Runtime.Versioning;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Markup.Xaml;
using MSCC.Avalonia.Services;
using MSCC.Avalonia.ViewModels;
using MSCC.Avalonia.Views;

namespace MSCC.Avalonia;

public partial class App : Application
{
    public override void Initialize()
    {
        AvaloniaXamlLoader.Load(this);
    }

    public override void OnFrameworkInitializationCompleted()
    {
        // Before the main window so a fresh config exists when the view model starts.
        // Windows only: Linux keeps its own init path.
        if (OperatingSystem.IsWindows())
            SeedWindowsConfig();

        if (ApplicationLifetime is IClassicDesktopStyleApplicationLifetime desktop)
        {
            // Closing the main window ends the app even if a side window (Remote) is open.
            desktop.ShutdownMode = ShutdownMode.OnMainWindowClose;
            desktop.MainWindow = new MainWindow
            {
                DataContext = new MainViewModel(),
            };
            if (OperatingSystem.IsWindows())
                WindowsConfigSeeder.FlushPendingLog();
        }

        base.OnFrameworkInitializationCompleted();
    }

    /// <summary>
    /// Seed missing host config from init-files. Exceptions stay inside the seeder.
    /// </summary>
    [SupportedOSPlatform("windows")]
    private static void SeedWindowsConfig()
    {
        try
        {
            WindowsConfigSeeder.SeedFromInstall(WindowsAudioConfig.ConfigDirectory);
        }
        catch
        {
            // Never stop startup.
        }
    }
}
