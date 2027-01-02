using System;
using System.ComponentModel;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Data;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Threading;
using MSCC.Core.Domain;
using MSCC.Core.Services;
using MSCC.Wpf.ViewModels;

namespace MSCC.Wpf;

public partial class MainWindow : Window
{
    public MainViewModel? ViewModel => DataContext as MainViewModel;

    /// <summary>Favorites: double-click a row recalls it (Ron 2026-12-01; RECALL button removed).</summary>
    private void FavoriteRow_MouseDoubleClick(object sender, MouseButtonEventArgs e)
    {
        if (e.ChangedButton != MouseButton.Left) return;
        if (sender is not DataGridRow { Item: MSCC.Wpf.Favorites.FavoriteEntry fav } || ViewModel is not { } vm) return;
        vm.SelectedFavorite = fav;
        if (vm.RecallFavoriteCommand.CanExecute(null))
            vm.RecallFavoriteCommand.Execute(null);
        e.Handled = true;
    }

    /// <summary>Favorites: Enter recalls the highlighted favorite (instead of moving down a row).</summary>
    private void FavoritesGrid_PreviewKeyDown(object sender, KeyEventArgs e)
    {
        if (e.Key != Key.Enter && e.Key != Key.Return) return;
        if (ViewModel is not { SelectedFavorite: not null } vm) return;
        if (vm.RecallFavoriteCommand.CanExecute(null))
            vm.RecallFavoriteCommand.Execute(null);
        e.Handled = true;
    }
    private bool _pwrCalTabActive;
    private bool _ampCalTabActive;
    private bool _txIqTabActive;
    private bool _rxIqTabActive;
    private bool _freqCalTabActive;
    private bool _freqCalRestorePending;
    private bool _freqCalResetPendingAuto;
    private int _freqCalProgressSteps;
    private bool _exiting;

    private static readonly SolidColorBrush FreqCalBusyBrush = CreateFreqCalBrush(0xFF, 0xC0, 0x00);
    private static readonly SolidColorBrush FreqCalOkBrush = CreateFreqCalBrush(0x00, 0xFF, 0xAA);
    private static readonly SolidColorBrush FreqCalFailBrush = CreateFreqCalBrush(0xFF, 0x55, 0x55);
    private static readonly SolidColorBrush FreqCalIdleBrush = CreateFreqCalBrush(0x00, 0xFF, 0xAA);

    private static SolidColorBrush CreateFreqCalBrush(byte r, byte g, byte b)
    {
        var brush = new SolidColorBrush(Color.FromRgb(r, g, b));
        brush.Freeze();
        return brush;
    }

    /// <summary>The manual in the PC's PDF program; from GitHub when it is not installed.</summary>
    private void OpenManual()
    {
        string target = ManualFile.Target(AppContext.BaseDirectory);
        try
        {
            System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(target) { UseShellExecute = true });
        }
        catch (Exception ex)
        {
            ViewModel?.MonitorTextBoxText($" USER MANUAL: can't open {target}: {ex.Message}");
            MessageBox.Show(this, "Windows could not open the user manual. It is here:\n\n" + target +
                "\n\nA PDF program or a web browser can open it.", "MSCC User Manual", MessageBoxButton.OK, MessageBoxImage.Information);
        }
    }

    public MainWindow()
    {
        try
        {
            InitializeComponent();
            CommandBindings.Add(new CommandBinding(ApplicationCommands.Help, (_, _) => OpenManual()));   // F1 and SETTINGS, USER MANUAL

            // First launch / missing AppData: copy init-files templates (never overwrite existing).
            // Replaces Initialize.bat for normal installs.
            bool wasFirstRun = ConfigBootstrap.IsLikelyFirstRun();
            int seeded = ConfigBootstrap.SeedMissingConfigFiles();
            // Old short audio names ("Speakers") -> full device names, before servers start (12.15.4).
            var audioNameLog = AudioDeviceConfig.UpgradeShortNames();

            // Restore last window position/size/state from MSCC_Client.ini
            RestoreWindowPlacement();

            // Apply UI chrome (window bg + gold buttons) from Settings → UI Appearance names in INI
            ApplyUiChromeTheme();

            // Default (and only): use the real UdpRadioService.
            // It launches the subsystems (ms-sdr-MKII.exe, mscc-recv.exe, Mscc-trans.exe) from AppContext.BaseDirectory
            // (the folder containing this exe, typically C:\mscc-net9 after build copy).
            // All client settings (including connection) now load from MSCC_Client.ini.
            DataContext = new MainViewModel();
            if (ViewModel != null)
            {
                ViewModel.FirmwarePersonalityFromRadio += OnFirmwarePersonalityFromRadio;
                ViewModel.FrequencyReportedForConnectSafety += OnFrequencyReportedForConnectSafety;
                ViewModel.PropertyChanged += OnViewModelPropertyChanged;
            }

            // Load client settings (MSCC_Client.ini) at startup (spectrum, window, time display, etc.).
            SpectrumWaterfallSettings.Load();

            // Auto-scroll the debug log list when new ViewModel?.MonitorTextBoxText messages arrive.
            // Uses the ObservableCollection (virtualized ListBox in Aud/Sys tab) for performance with high-volume logging.
            if (DataContext is MainViewModel vm)
            {
                if (seeded > 0)
                    vm.MonitorTextBoxText($" Config seed: copied {seeded} template file(s) into %LocalAppData%\\MSCC-NET9");
                foreach (string line in audioNameLog)
                    vm.MonitorTextBoxText(" " + line);
                vm.RefreshSetupStatus();
                vm.TimeDisplayOn = SpectrumWaterfallSettings.TimeDisplayOn;
                vm.BacklightPercent = SpectrumWaterfallSettings.BacklightPercent;
                vm.TintOffset = SpectrumWaterfallSettings.TintOffset;
                vm.AutoTuneOnBandChange = SpectrumWaterfallSettings.AutoTuneOnBandChange;
                Skins.SkinManager.LoadCustom();
                Skins.SkinManager.Apply(SpectrumWaterfallSettings.Skin, applySpectrum: false);   // "Off" = today's look; the ini keeps the spectrum colours
                // Re-apply after SpectrumWaterfallSettings.Load() in this ctor (VM may have read earlier static load).
                // Set backing preference without relying on property order: assign after load.
                if (vm.AutoStartServers != SpectrumWaterfallSettings.AutoStartServers)
                    vm.AutoStartServers = SpectrumWaterfallSettings.AutoStartServers;
                if (vm.LaunchServersOnStart != SpectrumWaterfallSettings.LaunchServersOnStart)
                    vm.LaunchServersOnStart = SpectrumWaterfallSettings.LaunchServersOnStart;
                vm.EnforceLaunchServersForHost("startup");   // remote Host -> Launch Servers off
                // External electronic keyer sticky (PROFICIO-MKII) — re-sync after Load().
                if (vm.ExternalElectronicKeyer != SpectrumWaterfallSettings.ExternalElectronicKeyer)
                    vm.ExternalElectronicKeyer = SpectrumWaterfallSettings.ExternalElectronicKeyer;

                // Analog meter Peak/HOLD (sticky). Set fields before first meter paint if possible;
                // property set will Save again (harmless).
                vm.SmeterHold = SpectrumWaterfallSettings.SmeterHold;
                vm.PeakNeedleOn = SpectrumWaterfallSettings.SmeterPeak;
                vm.SmeterShowDbm = SpectrumWaterfallSettings.SmeterShowDbm;
                vm.AlcHold = SpectrumWaterfallSettings.AlcHold;
                vm.AlcPeakNeedleOn = SpectrumWaterfallSettings.AlcPeak;
                // AMP defaults off at startup; use AMP-off Tune Power store.
                vm.TunePowerPercent = SpectrumWaterfallSettings.GetTunePowerForAmp(vm.AmpOn);
                vm.CwPowerPercent = SpectrumWaterfallSettings.CwPower;
                vm.SsbPowerPercent = SpectrumWaterfallSettings.SsbPower;
                vm.AmCarrierPercent = SpectrumWaterfallSettings.AmCarrier;
                vm.FmPowerPercent = SpectrumWaterfallSettings.FmPower;
                vm.FmCtcssIndex = SpectrumWaterfallSettings.FmCtcss;
                vm.LoadTxBandwidth(SpectrumWaterfallSettings.TxBandwidth);   // sticky TX BW (Ron 2026-11-30)
                vm.FmSquelch = SpectrumWaterfallSettings.FmSquelch;
                vm.StepIndex = SpectrumWaterfallSettings.StepIndex;
                vm.MonitorTextBoxText(" MainWindow ctor complete (single VM, XAML DC removed)");

                // Subscribe so that band reports (CMD_GET_SET_STARTUP_BAND etc.) that set RadioState.CurrentBand
                // will update the visual "active" highlight on the matching band button (and the band label).
                vm.RadioState.PropertyChanged += (s, e) =>
                {
                    if (e.PropertyName == nameof(RadioState.CurrentBand))
                    {
                        Dispatcher.BeginInvoke(() =>
                        {
                            UpdateBandButtonVisuals();
                            ApplyWaterfallBankForActiveBand();
                        });
                    }
                };

                // AMP gate: leave AMP CAL when AMP off; leave TRANS CAL / TX IQ when AMP on.
                vm.PropertyChanged += (_, e) =>
                {
                    if (e.PropertyName != nameof(MainViewModel.AmpOn)) return;
                    Dispatcher.BeginInvoke(LeaveCalTabsIfAmpGateClosed);
                };

                // Initial band highlight + Proficio default (LF grayed) + GEN list after layout.
                // First run / incomplete local setup: open Settings once so COM + audio can be set.
                Dispatcher.BeginInvoke(() =>
                {
                    ApplyRadioModelBandGating();
                    SyncGenButtonForRadioModel(retuneIfOnGen: false);
                    vm.RefreshSetupStatus();
                    if (wasFirstRun || (vm.LaunchServersOnStart && !vm.CanStartLocalRadioSession))
                    {
                        SelectSettingsTab();
                        vm.MonitorTextBoxText(
                            " Setup: open Settings → set COM port and operator speaker, then press Connect");
                    }
                });

                // Wire calibration progress/status reports (for Freq Cal tab CHECK implementation)
                vm.RadioService.CalProgressReported += OnCalProgressReported;
                vm.RadioService.CalStatusReported += OnCalStatusReported;
                vm.RadioService.CalAbortStateReported += OnCalAbortStateReported;
                vm.RadioService.CalDeltaReported += OnCalDeltaReported;
                vm.RadioService.CalPpmReported += OnCalPpmReported;
                vm.RadioService.CalResultReported += OnCalResultReported;
            }

            // Hook close (X button / Alt-F4 / system close) so we can send CMD_SET_STOP (0xFF) to ms-sdr
            // (matching original Form1_Closing + Shutdown_by_System) + kill any child subsystems we launched.
            // This prevents zombie/orphaned processes (the "zombie" behavior when just letting the process die).
            this.Closing += MainWindow_Closing;

            // Additional safety: log when the window is actually laid out and visible, and force it to front.
            this.Loaded += MainWindow_Loaded;
        }
        catch (Exception ex)
        {
            // Ensure we always log the root cause to the file (even if DebugMonitor not fully wired).
            // This surfaces XAML/runtime load errors that previously caused "logs but no UI".
            try
            {
                MSCC.Core.Logging.DebugMonitor.MonitorTextBoxText($"!!! MAINWINDOW CTOR/XAML EXCEPTION: {ex.Message}");
            }
            catch { }

            try
            {
                string logDir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "MSCC-NET9", "logs");
                Directory.CreateDirectory(logDir);
                File.AppendAllText(Path.Combine(logDir, "crash.log"),
                    $"{DateTime.Now:yyyy-MM-dd HH:mm:ss} MAINWINDOW LOAD CRASH:\n{ex}\n\n");
            }
            catch { }

            // Show a visible error UI instead of a blank/no window (so user sees the problem + log hint).
            var errorContent = new TextBlock
            {
                Text = "MSCC failed to initialize the main window (see logs).\n\n" +
                       "Check %LocalAppData%\\MSCC-NET9\\logs\\mscc.log and crash.log for the full exception.\n\n" +
                       ex.ToString(),
                Foreground = Brushes.OrangeRed,
                Background = Brushes.Black,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11,
                Padding = new Thickness(12),
                TextWrapping = TextWrapping.Wrap
            };
            Content = errorContent;
            // Let the window still appear with the error details.
        }
    }

    private void SpectrumControl_FrequencyClicked(object? sender, long frequency)
    {
        // Click-to-tune path: apply AUTO SNAP (S/W popup) when enabled and not CW
        ViewModel.TuneToFrequency(frequency, fromSpectrumClick: true);
    }

    private void RitToggle_Click(object sender, RoutedEventArgs e)
    {
        if (ViewModel == null || !ViewModel.IsVfoAActive) return;   // 12.20: RIT is VFO A only
        var v = ViewModel.RadioState.VfoA;
        v.RitOn = !v.RitOn;   // VfoA.RitOn -> SetRitAsync + ini
        ViewModel.MonitorTextBoxText($" RIT button: {(v.RitOn ? "on" : "off")}");
    }

    private void ClearRit_Click(object sender, RoutedEventArgs e)
    {
        if (ViewModel != null && ViewModel.IsVfoAActive)
        {
            // Slider only: the RIT button stays as it is (Ron 2026-11-13). 12.20: VFO A only.
            ViewModel.RadioState.VfoA.RitOffsetHz = 0;
            ViewModel.MonitorTextBoxText(" Clear RIT: offset reset to 0");
        }
    }

    private void OnViewModelPropertyChanged(object? sender, System.ComponentModel.PropertyChangedEventArgs e)
    {
        if (e.PropertyName == nameof(MainViewModel.IsRadioRunning))
        {
            ReenterFreqCalIfTabStillOpen();
            if (ViewModel?.IsRadioRunning == false && !_exiting)
                Dispatcher.BeginInvoke(ShowMainIfCalTabClosedByDisconnect);
        }
    }

    /// <summary>
    /// Disconnect closed the cal session (carrier off, frequency and mode restored). Show MAIN: after the
    /// next Connect the tab would still be open without a saved state to go back to.
    /// </summary>
    private void ShowMainIfCalTabClosedByDisconnect()
    {
        if (ViewModel == null || ViewModel.IsRadioRunning) return;
        if ((_txIqTabActive || _pwrCalTabActive || _ampCalTabActive) && MainTabControl.Items.Count > 0)
            MainTabControl.SelectedIndex = 0;   // MAIN
    }

    /// <summary>Start with FREQ CAL still selected: snapshot again and return to CW / 600 / 200.</summary>
    private void ReenterFreqCalIfTabStillOpen()
    {
        if (ViewModel == null || !ViewModel.IsRadioRunning) return;
        if (!Dispatcher.CheckAccess())
        {
            Dispatcher.BeginInvoke(ReenterFreqCalIfTabStillOpen);
            return;
        }
        if (!ReferenceEquals(MainTabControl.SelectedItem, FreqCalTabItem)) return;
        if (_freqCalTabActive) return;
        _freqCalTabActive = true;
        ViewModel.EnterFreqCalTab();
        ViewModel.MonitorTextBoxText(" Freq Cal: Start with tab open, re-applied CW/600/200");
    }

    private void OnFrequencyReportedForConnectSafety()
    {
        if (!Dispatcher.CheckAccess())
        {
            Dispatcher.BeginInvoke(OnFrequencyReportedForConnectSafety);
            return;
        }
        if (ViewModel == null) return;
        if (!MainViewModel.TryParseFirmwareMajor(ViewModel.FirmwareVersion, out _))
            return;
        RetuneIfIllegalForRadioPersonality(IsGeminusModelSelected());
    }

    private void OnFirmwarePersonalityFromRadio(string firmwareVersion)
    {
        if (!Dispatcher.CheckAccess())
        {
            Dispatcher.BeginInvoke(() => OnFirmwarePersonalityFromRadio(firmwareVersion));
            return;
        }
        ApplyRadioModelFromFirmware(firmwareVersion);
    }

    /// <summary>
    /// Map 0xB2 major to Geminus/Proficio band gating. Unknown / "--" leaves INI last-used.
    /// </summary>
    private void ApplyRadioModelFromFirmware(string firmwareVersion)
    {
        if (!MainViewModel.TryParseFirmwareMajor(firmwareVersion, out int major))
            return;
        if (!MainViewModel.TryFirmwareMajorToGeminus(major, out bool geminus))
        {
            ViewModel?.MonitorTextBoxText($" Radio model: FW {firmwareVersion} major {major} unknown — keep last-used gating");
            return;
        }
        ApplyRadioModelSelection(geminus, fromFirmware: true);
        // Keyer type from firmware (12.15.5): after the connect settles, since a change may ask to restart.
        Dispatcher.BeginInvoke(DispatcherPriority.ApplicationIdle,
            () => ViewModel?.ApplyKeyerTypeFromFirmware(major));
        ApplyWaterfallBankForActiveBand();
        _illegalRetuneSent = false;   // new firmware report (connect / radio swap): allow one correction
        RetuneIfIllegalForRadioPersonality(geminus);
    }

    /// <summary>
    /// Port of Stew's Avalonia 7c815f67 startup-tune hardening (Ron 2026-11-30): one correction per
    /// illegal episode. Before, every illegal frequency report sent another retune, so a retune that
    /// did not take (e.g. a bad saved LAST_HF / LAST_LF) kept sending. A legal report ends the episode.
    /// </summary>
    private bool _illegalRetuneSent;

    /// <summary>
    /// If reported freq is illegal for this FW personality, retune LAST_HF / LAST_LF (or ship default).
    /// Same-radio reconnect with a legal freq is left alone.
    /// </summary>
    private void RetuneIfIllegalForRadioPersonality(bool geminus)
    {
        if (ViewModel == null) return;
        long freq = ViewModel.RadioState.ActiveVfo.FrequencyHz;
        bool illegal = geminus
            ? freq >= 1_800_000
            : freq > 0 && freq < 1_800_000;
        if (!illegal)
        {
            _illegalRetuneSent = false;
            return;
        }
        if (_illegalRetuneSent) return;
        _illegalRetuneSent = true;

        long target = geminus
            ? (SpectrumWaterfallSettings.LastLfFreq > 0
                ? SpectrumWaterfallSettings.LastLfFreq
                : SpectrumWaterfallSettings.DefaultLastLfFreq)
            : (SpectrumWaterfallSettings.LastHfFreq > 0
                ? SpectrumWaterfallSettings.LastHfFreq
                : SpectrumWaterfallSettings.DefaultLastHfFreq);
        string mode = geminus
            ? SpectrumWaterfallSettings.LastLfMode
            : SpectrumWaterfallSettings.LastHfMode;
        ViewModel.MonitorTextBoxText(
            $" Connect safety: {freq} Hz illegal for {(geminus ? "Geminus" : "Proficio")} → {target}");
        ViewModel.TuneToFrequency(target);
        if (!string.IsNullOrWhiteSpace(mode))
            ViewModel.ActiveMode = mode;
    }

    private void ApplyRadioModelSelection(bool nowGeminus, bool fromFirmware)
    {
        _isGeminus = nowGeminus;
        SpectrumWaterfallSettings.SwitchRadioModelWaterfall(nowGeminus);
        ApplyRadioModelBandGating();
        SyncGenButtonForRadioModel(retuneIfOnGen: !fromFirmware);
        if (ViewModel != null)
        {
            ViewModel.IsGeminusRadioModel = nowGeminus;
            string how = fromFirmware ? "from FW" : "manual";
            ViewModel.MonitorTextBoxText(
                nowGeminus
                    ? $" Radio model: Geminus ({how}) — LF waterfall bank; HF grayed; 2200/630 on"
                    : $" Radio model: Proficio ({how}) — HF waterfall bank; LF grayed; GEN=WWV/RWM/USER");
        }
    }

    private async void SwrMeterFace_ResetRequested(object sender, RoutedEventArgs e)
    {
        if (ViewModel == null) return;
        await ViewModel.ResetSwrFaultAsync();
    }

    /// <summary>The chrome colors changed (pickers or skin): the Remote window follows while it is open.</summary>
    public static event Action? ChromeApplied;

    /// <summary>
    /// Live-apply UI chrome from <see cref="SpectrumWaterfallSettings"/> (Settings → UI Appearance).
    /// Updates DynamicResource brushes so MsccGoldButtonStyle and window background refresh immediately.
    /// </summary>
    public void ApplyUiChromeTheme()
    {
        try
        {
            Color bg = UiChromeTheme.ResolveBackground();
            Color panel = UiChromeTheme.ResolvePanel(bg);
            Color face = UiChromeTheme.ResolveButtonFace();
            Color border = UiChromeTheme.Darken(face, 0x22);
            Color hover = UiChromeTheme.Lighten(face, 0x22);
            // Selected = noticeably darker shade of the same button color
            Color selected = UiChromeTheme.Darken(face, 0x40);
            Color selectedBorder = UiChromeTheme.Darken(face, 0x55);
            // Readable text: dark on light faces, light on dark faces
            double lum = 0.299 * face.R + 0.587 * face.G + 0.114 * face.B;
            Color text = lum > 140 ? Colors.Black : Colors.White;

            // Text on panels (Volume, Temps, Versions, …): contrast against panel fill
            double panelLum = 0.299 * panel.R + 0.587 * panel.G + 0.114 * panel.B;
            Color primaryText = panelLum > 140 ? Colors.Black : Colors.White;
            // Match S/W page label gray (#D0D0D0) on dark panels; darker mute on light panels.
            Color mutedText = panelLum > 140
                ? Color.FromRgb(0x44, 0x44, 0x44)
                : Color.FromRgb(0xD0, 0xD0, 0xD0);

            SetResourceBrushColor("UiWindowBackgroundBrush", bg);
            SetResourceBrushColor("UiPanelBackgroundBrush", panel);
            SetResourceBrushColor("UiPrimaryTextBrush", primaryText);
            SetResourceBrushColor("UiMutedTextBrush", mutedText);
            Color accent = UiChromeTheme.ResolveAccent(bg);
            Color accentMuted = UiChromeTheme.Darken(accent, 0x66);
            SetResourceBrushColor("UiAccentBrush", accent);
            SetResourceBrushColor("UiAccentMutedBrush", accentMuted);
            SetResourceBrushColor("UiButtonFaceBrush", face);
            SetResourceBrushColor("UiButtonBorderBrush", border);
            SetResourceBrushColor("UiButtonHoverBrush", hover);
            SetResourceBrushColor("UiButtonHoverBorderBrush", face);
            SetResourceBrushColor("UiButtonPressedBrush", selected);
            SetResourceBrushColor("UiButtonTextBrush", text);
            SetResourceBrushColor("UiButtonSelectedBrush", selected);
            SetResourceBrushColor("UiButtonSelectedBorderBrush", selectedBorder);
            // Fixed alert red for PTT / TUN / AMP when latched on
            SetResourceBrushColor("UiButtonAlertBrush", Color.FromRgb(0xE5, 0x39, 0x35));
            SetResourceBrushColor("UiButtonAlertBorderBrush", Color.FromRgb(0xB7, 0x1C, 0x1C));

            // A skin (Settings -> SKINS) wins over the colour pickers; Off leaves the picker colours.
            Skins.SkinManager.ReapplyLegacy(Resources);

            // Ensure window background is bound/updated even if style missed it
            if (Resources["UiWindowBackgroundBrush"] is SolidColorBrush winBrush)
                Background = winBrush;

            // Refresh band "active" paints so selected band tracks the new palette
            UpdateBandButtonVisuals();
            ChromeApplied?.Invoke();
        }
        catch (Exception ex)
        {
            try { ViewModel?.MonitorTextBoxText($" ApplyUiChromeTheme error: {ex.Message}"); } catch { }
        }
    }

    private void SetResourceBrushColor(string key, Color color)
    {
        if (Resources[key] is SolidColorBrush brush)
        {
            // Replace brush so DynamicResource consumers pick up the change reliably
            var next = new SolidColorBrush(color);
            next.Freeze();
            Resources[key] = next;
        }
        else
        {
            var created = new SolidColorBrush(color);
            created.Freeze();
            Resources[key] = created;
        }
    }

    /// <summary>True when firmware (or the sticky RADIO_MODEL ini) selected Geminus band gating.</summary>
    private bool _isGeminus;
    private bool IsGeminusModelSelected() => _isGeminus;

    /// <summary>
    /// Enable/disable band buttons by selected radio model:
    /// Proficio → HF (160–10) on, LF (2200/630) grayed;
    /// Geminus → LF on, HF grayed.
    /// GEN stays enabled for both (LF GEN presets later).
    /// </summary>
    /// <summary>
    /// S/W bank follows CurrentBand (LF 2200/630 vs HF including GEN).
    /// Does not change band gray-out (firmware major owns gating).
    /// </summary>
    private void ApplyWaterfallBankForActiveBand()
    {
        if (ViewModel == null) return;
        string band = ViewModel.RadioState.CurrentBand ?? "";
        bool lf = SpectrumWaterfallSettings.IsLfWaterfallBand(band);
        SpectrumWaterfallSettings.ApplyWaterfallBankForActiveBand(band);
        ViewModel.SyncSpecWaterfallWindow();
        ViewModel.MonitorTextBoxText(
            lf ? $" S/W follow band {band} → LF bank" : $" S/W follow band {band} → HF bank");
    }

    private void ApplyRadioModelBandGating()
    {
        var panel = this.FindName("BandButtonsPanel") as StackPanel;
        if (panel == null) return;

        bool geminus = IsGeminusModelSelected();

        // Geminus: deeper S/W BASELINE pull-down for LF noise floor; Proficio keeps HF mapping.
        Controls.SpectrumColorSettings.SetGeminusBaselineRange(geminus);
        if (ViewModel != null)
            ViewModel.IsGeminusRadioModel = geminus;

        foreach (var child in panel.Children)
        {
            if (child is not Button btn) continue;

            if (btn.Name == "GenBandButton")
            {
                btn.IsEnabled = true;
                continue;
            }

            if (btn.Name == "Band2200Button" || btn.Name == "Band630Button")
            {
                // LF: Geminus only
                btn.IsEnabled = geminus;
                continue;
            }

            // Remaining named/unnamed band buttons in the panel are HF (160–10)
            btn.IsEnabled = !geminus;
        }

        // Re-apply active highlight so disabled buttons don't keep "active" gold/red look
        UpdateBandButtonVisuals();
    }

    private void BandButton_Click(object sender, RoutedEventArgs e)
    {
        if (sender is Button btn && long.TryParse(btn.Tag?.ToString(), out long freq) && ViewModel != null)
        {
            // Respect radio-model gating (disabled buttons should not fire, but guard anyway).
            if (!btn.IsEnabled)
                return;

            string currentBand = ViewModel.RadioState.CurrentBand;
            string bandName = GetBandNameForFreq(freq);

            // Band stack (2026-12-04): the same band again = next register.
            if (!string.IsNullOrEmpty(currentBand) &&
                string.Equals(currentBand, bandName, StringComparison.OrdinalIgnoreCase))
            {
                ViewModel.StepBandStack(bandName);
                UpdateBandButtonVisuals();
                return;
            }

            if (!string.IsNullOrEmpty(currentBand))
            {
                ViewModel.PushBandStack(currentBand);   // leaving: this spot -> register 1
                ViewModel.SaveLastUsedForCurrentBand();
            }

            ViewModel.RadioState.CurrentBand = bandName;  // switch band first so subsequent freq/mode/filter sets save under the correct band
            ViewModel.LoadLastUsedForBand(bandName, freq);
            ViewModel.MonitorTextBoxText($" Band button clicked: {bandName} @ {freq}");
            if (!string.Equals(currentBand, bandName, StringComparison.OrdinalIgnoreCase))
                ViewModel.RequestAutoTune("band button");

            UpdateBandButtonVisuals();
        }
    }

    // ---- Band stack right-click + register mark (2026-12-04) ----

    private readonly Dictionary<Button, string> _bandButtonText = new();

    /// <summary>Right-click a band button: its 3 registers (click one to go there) and Clear.</summary>
    private void BandButton_RightClick(object sender, MouseButtonEventArgs e)
    {
        if (sender is not Button btn || ViewModel is not { } vm || !btn.IsEnabled) return;
        if (!long.TryParse(btn.Tag?.ToString(), out long freq) || btn.Name == "GenBandButton") return;
        e.Handled = true;
        string band = GetBandNameForFreq(freq);
        var regs = vm.GetBandStack(band);
        bool here = string.Equals(vm.RadioState.CurrentBand, band, StringComparison.OrdinalIgnoreCase);
        int pos = vm.BandStackPosition(band);
        var menu = new ContextMenu { PlacementTarget = btn };
        menu.Items.Add(new MenuItem { Header = $"{band.ToUpperInvariant()} band stack ({(vm.UseVfoBLastUsedFile ? "VFO B" : "VFO A")})", IsEnabled = false, FontWeight = FontWeights.Bold });
        for (int i = 0; i < 3; i++)
        {
            var r = regs[i];
            int index = i;
            var item = new MenuItem
            {
                Header = r.IsEmpty ? $"{i + 1}:  (empty)" : $"{i + 1}:  {r.Freq / 1_000_000.0:F6}  {r.Mode}",
                IsEnabled = !r.IsEmpty,
                IsCheckable = false,
                IsChecked = here && pos == i,
            };
            item.Click += (_, _) =>
            {
                string from = vm.RadioState.CurrentBand ?? "";
                if (!string.Equals(from, band, StringComparison.OrdinalIgnoreCase))
                {
                    if (!string.IsNullOrEmpty(from)) { vm.PushBandStack(from); vm.SaveLastUsedForCurrentBand(); }
                    vm.RadioState.CurrentBand = band;
                }
                vm.RecallBandStack(band, index);
                if (!string.Equals(from, band, StringComparison.OrdinalIgnoreCase))
                    vm.RequestAutoTune("band stack");
                UpdateBandButtonVisuals();
            };
            menu.Items.Add(item);
        }
        menu.Items.Add(new Separator());
        var clear = new MenuItem { Header = "Clear (keep register 1)" };
        clear.Click += (_, _) => { vm.ClearBandStack(band); UpdateBandButtonVisuals(); };
        menu.Items.Add(clear);
        menu.IsOpen = true;
    }

    /// <summary>The active band's button shows its register (e.g. "20 ²") when the band has more than one.</summary>
    private void UpdateBandStackMarks()
    {
        if (ViewModel is not { } vm || FindName("BandButtonsPanel") is not StackPanel panel) return;
        string current = vm.RadioState.CurrentBand ?? "";
        string[] marks = { "\u00B9", "\u00B2", "\u00B3" };
        foreach (var child in panel.Children)
        {
            if (child is not Button btn || btn.Name == "GenBandButton") continue;
            if (!long.TryParse(btn.Tag?.ToString(), out long f)) continue;
            if (!_bandButtonText.ContainsKey(btn))
            {
                if (btn.Content is not string text) continue;
                _bandButtonText[btn] = text;
                btn.MouseRightButtonUp += BandButton_RightClick;
            }
            string band = GetBandNameForFreq(f);
            string label = _bandButtonText[btn];
            if (string.Equals(band, current, StringComparison.OrdinalIgnoreCase) && vm.BandStackCount(band) > 1)
                label += marks[Math.Clamp(vm.BandStackPosition(band), 0, 2)];
            btn.Content = label;
        }
    }

    private void GenBandButton_Click(object sender, RoutedEventArgs e)
    {
        if (ViewModel == null) return;
        var btn = sender as Button;
        if (btn == null) return;
        ViewModel.EndTuneBeforeChange("GEN band");

        var opts = GetActiveGenOptions();
        string currentBand = ViewModel.RadioState.CurrentBand ?? "";
        bool enteringGen = currentBand != "gen";

        if (enteringGen && !string.IsNullOrEmpty(currentBand))
        {
            ViewModel.SaveLastUsedForCurrentBand();
        }

        // Determine the sub-preset to activate:
        // - If entering GEN from another band: use whatever label is currently shown on the button (no rotate).
        // - If already on GEN: advance to the next (rotate).
        string currentLabel = btn.Content?.ToString() ?? opts[0].Label;
        int currentIdx = Array.FindIndex(opts, o => o.Label == currentLabel);
        if (currentIdx < 0) currentIdx = 0;

        if (enteringGen)
        {
            _genIndex = currentIdx;   // do NOT rotate on entry click
        }
        else
        {
            _genIndex = (currentIdx + 1) % opts.Length;
        }

        var opt = opts[_genIndex];
        long freq = opt.Freq;
        btn.Content = opt.Label;
        btn.Tag = freq.ToString();
        _currentGenLabel = opt.Label;
        ViewModel.CurrentGenSub = _currentGenLabel;

        string bandName = "gen";
        _previousBand = "gen";
        ViewModel.RadioState.CurrentBand = bandName;

        long useFreq = freq;
        // Proficio USER slot last-used is per-VFO (A vs B files). Geminus has only fixed cal carriers.
        var (savedF, m, l, h, c) = SpectrumWaterfallSettings.LoadLastUsedForBand(
            bandName, forVfoB: ViewModel.UseVfoBLastUsedFile);
        if (opt.Label == "USER" && savedF > 0)
            useFreq = savedF;

        string useM = !string.IsNullOrEmpty(m) ? m : MainViewModel.DefaultModeForFrequency(useFreq);

        // Fixed presets (WWV/RWM or LF cal) do not overwrite USER last-used
        ViewModel.SuppressLastUsedSave = (opt.Label != "USER");
        ViewModel.TuneToFrequency(useFreq);
        ViewModel.ActiveMode = useM;
        if (l >= 0) ViewModel.LowCutIndex = l;
        if (h >= 0) ViewModel.HighCutIndex = h;
        if (c >= 0) ViewModel.CwFilterIndex = c;
        ViewModel.SuppressLastUsedSave = false;

        btn.Tag = useFreq.ToString();

        string model = IsGeminusModelSelected() ? "Geminus" : "Proficio";
        ViewModel.MonitorTextBoxText(
            enteringGen
                ? $" Gen ({model}) to {opt.Label} @ {useFreq}"
                : $" Gen ({model}) rotated to {opt.Label} @ {useFreq}");

        UpdateBandButtonVisuals();
    }

    /// <summary>Proficio GEN list vs Geminus LF freq-cal carriers.</summary>
    private (string Label, long Freq)[] GetActiveGenOptions() =>
        IsGeminusModelSelected() ? _genOptionsGeminus : _genOptionsProficio;

    /// <summary>
    /// After Proficio ↔ Geminus switch, put GEN button on the correct preset list.
    /// If already on "gen", retune to the selected LF/HF carrier so the radio matches the button.
    /// </summary>
    private void SyncGenButtonForRadioModel(bool retuneIfOnGen)
    {
        var opts = GetActiveGenOptions();
        var btn = this.FindName("GenBandButton") as Button;
        if (btn == null) return;

        // Prefer match by current frequency; else first entry of the active list
        long freqNow = ViewModel?.RadioState.ActiveVfo.FrequencyHz ?? 0;
        int idx = Array.FindIndex(opts, o => o.Freq == freqNow);
        if (idx < 0)
        {
            // Keep label if it exists on the new list
            string label = btn.Content?.ToString() ?? "";
            idx = Array.FindIndex(opts, o => o.Label == label);
        }
        if (idx < 0) idx = 0;

        _genIndex = idx;
        var opt = opts[_genIndex];
        btn.Content = opt.Label;
        btn.Tag = opt.Freq.ToString();
        _currentGenLabel = opt.Label;
        if (ViewModel != null)
            ViewModel.CurrentGenSub = _currentGenLabel;

        bool onGen = string.Equals(ViewModel?.RadioState.CurrentBand, "gen", StringComparison.OrdinalIgnoreCase);
        if (retuneIfOnGen && onGen && ViewModel != null)
        {
            ViewModel.SuppressLastUsedSave = true;
            try
            {
                ViewModel.TuneToFrequency(opt.Freq);
                ViewModel.ActiveMode = MainViewModel.DefaultModeForFrequency(opt.Freq);
            }
            finally
            {
                ViewModel.SuppressLastUsedSave = false;
            }
            ViewModel.MonitorTextBoxText($" Gen list switched for radio model → {opt.Label} @ {opt.Freq}");
        }

        UpdateBandButtonVisuals();
    }

    /// <summary>
    /// If AMP state invalidates the current cal tab, switch to MAIN (leave handlers run via SelectionChanged).
    /// </summary>
    private void LeaveCalTabsIfAmpGateClosed()
    {
        if (ViewModel == null || MainTabControl == null) return;
        var selected = MainTabControl.SelectedItem as TabItem;
        if (selected == null) return;

        bool onAmpCal = ReferenceEquals(selected, AmpCalTabItem);
        bool onTransCal = ReferenceEquals(selected, PwrCalTabItem);
        bool onTxIq = ReferenceEquals(selected, TxIqTabItem);

        // AMP off → AMP CAL disabled; AMP on → TRANS CAL / TX IQ disabled
        if ((onAmpCal && !ViewModel.IsAmpCalTabEnabled) ||
            (onTransCal && !ViewModel.IsPowerCalTabEnabled) ||
            (onTxIq && !ViewModel.IsTxIqTabEnabled))
        {
            // First tab is MAIN
            if (MainTabControl.Items.Count > 0)
                MainTabControl.SelectedIndex = 0;
        }
    }

    /// <summary>
    /// Snapshot operating state on enter TRANS CAL / AMP CAL; restore+send to ms-sdr on leave.
    /// </summary>
    private void MainTabControl_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        // Only our main tab strip (ignore nested ListBox/ComboBox SelectionChanged bubble)
        if (!ReferenceEquals(sender, MainTabControl) && !ReferenceEquals(e.Source, MainTabControl))
            return;
        if (ViewModel == null) return;

        var selected = MainTabControl.SelectedItem as TabItem;
        bool nowPwrCal = selected != null &&
                         (ReferenceEquals(selected, PwrCalTabItem) ||
                          string.Equals(selected.Header?.ToString(), "QRP CAL", StringComparison.Ordinal) ||
                          string.Equals(selected.Header?.ToString(), "TRANS CAL", StringComparison.Ordinal));
        bool nowAmpCal = selected != null &&
                         (ReferenceEquals(selected, AmpCalTabItem) ||
                          string.Equals(selected.Header?.ToString(), "AMP CAL", StringComparison.Ordinal));
        bool nowTxIq = selected != null &&
                       (ReferenceEquals(selected, TxIqTabItem) ||
                        string.Equals(selected.Header?.ToString(), "TX IQ", StringComparison.Ordinal));
        bool nowRxIq = selected != null &&
                       (ReferenceEquals(selected, RxIqTabItem) ||
                        string.Equals(selected.Header?.ToString(), "RX IQ", StringComparison.Ordinal));
        bool nowFreqCal = selected != null &&
                          (ReferenceEquals(selected, FreqCalTabItem) ||
                           string.Equals(selected.Header?.ToString(), "FREQ CAL", StringComparison.Ordinal));

        // A cal / IQ tab turns a user SPLIT off and greys the VFO row (Avalonia cmd-099b).
        ViewModel.CalOrIqTabOpen = nowPwrCal || nowAmpCal || nowTxIq || nowRxIq || nowFreqCal;
        ViewModel.MainTabSelected = selected != null && string.Equals(selected.Header?.ToString(), "MAIN", StringComparison.Ordinal);

        // FREQ CAL leave/block runs before any other cal tab can enter.
        if (nowFreqCal && !_freqCalTabActive)
        {
            if (_freqCalRestorePending)
            {
                // Returned before the run finished. Keep the CW session already snapshotted.
                _freqCalRestorePending = false;
                _freqCalTabActive = true;
            }
            else
            {
                _freqCalTabActive = true;
                ViewModel.EnterFreqCalTab();
            }
        }
        else if (!nowFreqCal && _freqCalTabActive)
        {
            bool blockForOtherCal = _freqCalInProgress && (nowPwrCal || nowAmpCal || nowTxIq);
            if (_freqCalManualMode || blockForOtherCal)
            {
                Dispatcher.BeginInvoke(() =>
                {
                    if (!ReferenceEquals(MainTabControl.SelectedItem, FreqCalTabItem))
                        MainTabControl.SelectedItem = FreqCalTabItem;
                });
                MessageBox.Show(
                    _freqCalManualMode
                        ? "EXIT MANUAL CALIBRATION FIRST."
                        : "FREQUENCY CALIBRATION IN PROGRESS.",
                    "MSCC",
                    MessageBoxButton.OK, MessageBoxImage.Asterisk);
                return;
            }
            if (_freqCalInProgress)
            {
                // MAIN and the other non-cal tabs: restore when the run reports a result.
                _freqCalTabActive = false;
                _freqCalRestorePending = true;
            }
            else
            {
                _freqCalTabActive = false;
                ViewModel.LeaveFreqCalTab();
            }
        }

        // Leave first. The old order opened QRP CAL before TX IQ was left, and TX IQ's restore then
        // moved the radio off the band QRP CAL had just selected.
        if (!nowPwrCal && _pwrCalTabActive)
        {
            _pwrCalTabActive = false;
            ViewModel.LeavePowerCalTab();
            // Band button highlight may need refresh after CurrentBand restore
            Dispatcher.BeginInvoke(UpdateBandButtonVisuals);
        }
        if (!nowAmpCal && _ampCalTabActive)
        {
            _ampCalTabActive = false;
            ViewModel.LeaveAmpCalTab();
            Dispatcher.BeginInvoke(UpdateBandButtonVisuals);
        }
        if (!nowTxIq && _txIqTabActive)
        {
            _txIqTabActive = false;
            ViewModel.LeaveTxIqTab();
            Dispatcher.BeginInvoke(UpdateBandButtonVisuals);
        }

        int enterSeq = ++_calTabEnterSeq;
        if (nowPwrCal && !_pwrCalTabActive)
            EnterCalTabAfterRestore(enterSeq, vm => { _pwrCalTabActive = true; vm.EnterPowerCalTab(); });
        else if (nowAmpCal && !_ampCalTabActive)
            EnterCalTabAfterRestore(enterSeq, vm => { _ampCalTabActive = true; vm.EnterAmpCalTab(); });
        else if (nowTxIq && !_txIqTabActive)
            EnterCalTabAfterRestore(enterSeq, vm => { _txIqTabActive = true; vm.EnterTxIqTab(); });

        if (nowRxIq && !_rxIqTabActive)
        {
            _rxIqTabActive = true;
            ViewModel.EnterRxIqTab();
        }
        else if (!nowRxIq && _rxIqTabActive)
        {
            _rxIqTabActive = false;
            ViewModel.LeaveRxIqTab();
            Dispatcher.BeginInvoke(UpdateBandButtonVisuals);
        }
    }

    private int _calTabEnterSeq;

    /// <summary>
    /// Open a cal tab once the previous one's restore (frequency, mode, tune power) has gone to the
    /// server. Skipped if another tab was selected meanwhile.
    /// </summary>
    private async void EnterCalTabAfterRestore(int seq, Action<MainViewModel> enter)
    {
        if (ViewModel is not { } vm) return;
        if (!vm.CalTabRestoreTask.IsCompleted)
        {
            vm.MonitorTextBoxText(" Cal tab ENTER: waiting for the previous cal tab to restore");
            try { await vm.CalTabRestoreTask; }
            catch { /* restore logs its own errors */ }
            if (seq != _calTabEnterSeq) return;
        }
        enter(vm);
    }

    private void StartStop_Click(object sender, RoutedEventArgs e)
    {
        if (ViewModel == null) return;

        // Toggle: Start when idle, Stop when running (Stop+Start = restart after COM change).
        if (ViewModel.IsRadioRunning)
        {
            if (_freqCalInProgress)
                _ = AbortFreqCalRunBestEffort();
            ResetFreqCalSessionOnStop();
            EndFreqCalAbortDrain("main stop");
            if (_freqCalTabActive)
            {
                _freqCalTabActive = false;
                ViewModel.LeaveFreqCalTab();
            }
            ViewModel.StopRadioService("manual");
            ViewModel.RefreshSetupStatus();
            return;
        }

        if (ViewModel.LaunchServersOnStart)
        {
            var setup = ConfigBootstrap.EvaluateLocalSetup(launchServers: true);
            if (!setup.IsComplete)
            {
                ViewModel.RefreshSetupStatus();
                var result = MessageBox.Show(
                    ConfigBootstrap.FormatStartBlockedMessage(setup) + "\n\nOpen Settings now?",
                    "MSCC — setup needed",
                    MessageBoxButton.YesNo,
                    MessageBoxImage.Information,
                    MessageBoxResult.Yes);
                if (result == MessageBoxResult.Yes)
                    SelectSettingsTab();
                return;
            }
        }

        ViewModel.StartRadioService("manual");
    }

    /// <summary>Select the SETTINGS tab (first-run / setup incomplete).</summary>
    public void SelectSettingsTab()
    {
        try
        {
            if (MainTabControl == null) return;
            foreach (var item in MainTabControl.Items)
            {
                if (item is TabItem ti &&
                    string.Equals(ti.Header?.ToString(), "SETTINGS", StringComparison.OrdinalIgnoreCase))
                {
                    MainTabControl.SelectedItem = ti;
                    break;
                }
            }
        }
        catch { /* ignore */ }
    }

    private void HostPick_OnSelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (DataContext is not ViewModels.MainViewModel vm) return;
        if (e.AddedItems.Count == 0) return;
        if (e.AddedItems[0] is string s && !string.IsNullOrWhiteSpace(s))
            vm.BackendIp = s.Trim();
    }

    private void ServerAddress_PreviewKeyDown(object sender, KeyEventArgs e)
    {
        if (e.Key == Key.Enter || e.Key == Key.Return)
        {
            if (sender is TextBox tb)
            {
                var binding = BindingOperations.GetBindingExpression(tb, TextBox.TextProperty);
                binding?.UpdateSource();
            }
            else if (sender is ComboBox cb)
            {
                var binding = BindingOperations.GetBindingExpression(cb, ComboBox.TextProperty);
                binding?.UpdateSource();
            }
            e.Handled = true;
        }
    }

    /// <summary>Click the Phones / Digital Volume or Mic Gain number: mute / unmute (Ron 2027-01-02).</summary>
    private void PhonesVolume_MuteClick(object sender, MouseButtonEventArgs e)
    {
        ViewModel?.TogglePhonesMute();
        e.Handled = true;
    }

    private void PhonesMic_MuteClick(object sender, MouseButtonEventArgs e)
    {
        ViewModel?.TogglePhonesMicMute();
        e.Handled = true;
    }

    private void DigitalMic_MuteClick(object sender, MouseButtonEventArgs e)
    {
        ViewModel?.ToggleDigitalMicMute();
        e.Handled = true;
    }

    private void DigitalVolume_MuteClick(object sender, MouseButtonEventArgs e)
    {
        ViewModel?.ToggleDigitalMute();
        e.Handled = true;
    }

    private void Slider_PreviewMouseWheel(object sender, MouseWheelEventArgs e)
    {
        if (sender is Slider slider)
        {
            double step = slider.SmallChange > 0 ? slider.SmallChange : 1.0;
            double delta = (e.Delta > 0) ? step : -step;
            slider.Value = Math.Max(slider.Minimum, Math.Min(slider.Maximum, slider.Value + delta));
            e.Handled = true;
        }
    }

    // ---- SPLIT right-click menu + XFC on VFO B right-click (Ron 2026-12-04) ----

    private static readonly int[] QuickSplitOffsets = { -10000, -5000, -2000, -1000, 1000, 2000, 3000, 5000, 10000 };

    /// <summary>Right-click VFO B: XFC on / off (only while split is on).</summary>
    private void VfoB_RightClick(object sender, MouseButtonEventArgs e)
    {
        if (ViewModel is not { } vm) return;
        e.Handled = true;
        if (vm.XfcActive) { vm.XfcEnd(); return; }
        if (!vm.SplitOn)
        {
            vm.MonitorTextBoxText(" XFC: turn SPLIT on first");
            return;
        }
        vm.XfcStart();
    }

    /// <summary>Right-click menu: fill the offset list, tick the saved one.</summary>
    private void SplitMenu_Opened(object sender, RoutedEventArgs e)
    {
        if (ViewModel is not { } vm) return;
        SplitOffsetMenu.Items.Clear();
        foreach (int hz in QuickSplitOffsets)
        {
            var item = new MenuItem
            {
                Header = $"{(hz >= 0 ? "+" : "-")}{Math.Abs(hz) / 1000} kHz",
                IsCheckable = true,
                IsChecked = vm.QuickSplitOffsetHz == hz,
                Tag = hz,
            };
            item.Click += (s, _) => { if (s is MenuItem { Tag: int v }) vm.QuickSplitOffsetHz = v; };
            SplitOffsetMenu.Items.Add(item);
        }
    }

    private void VfoFrequency_PreviewMouseWheel(object sender, MouseWheelEventArgs e)
    {
        if (sender is not TextBlock freqTb || ViewModel == null) return;

        string tag = freqTb.Tag?.ToString() ?? "";
        VfoState targetVfo = tag.StartsWith('A') ? ViewModel.RadioState.VfoA : ViewModel.RadioState.VfoB;

        // LCD face (2026-11-27): Tag "A"/"B" = big MHz.kHz digits ("14.074"), whose last digit is 1 kHz,
        // so add 3 to the digit power; Tag "AHz"/"BHz" = the small Hz digits ("000"), power as counted.
        int digitPowerOffset = tag.EndsWith("Hz", StringComparison.Ordinal) ? 0 : 3;

        // Frequency line is fixed F6 only (RIT is a separate line under the digits).
        string freqPart = freqTb.Text ?? "";
        if (string.IsNullOrWhiteSpace(freqPart)) return;

        Point pos = e.GetPosition(freqTb);
        if (pos.X < 0 || pos.X > freqTb.ActualWidth) return;

        // Measure with FormattedText for accurate per-character hit testing
        var typeface = new Typeface(freqTb.FontFamily, freqTb.FontStyle, freqTb.FontWeight, freqTb.FontStretch);
        double ppd = VisualTreeHelper.GetDpi(freqTb).PixelsPerDip;

        var ftFreq = new FormattedText(
            freqPart,
            CultureInfo.CurrentCulture,
            FlowDirection.LeftToRight,
            typeface,
            freqTb.FontSize,
            Brushes.Transparent,
            ppd);

        double freqPartWidth = ftFreq.Width;

        long step = 100; // fallback step
        bool isDigitPosition = false;

        if (pos.X < freqPartWidth)
        {
            // Find the char index whose rendered prefix first exceeds the mouse X
            int charIdx = 0;
            for (int i = 0; i < freqPart.Length; i++)
            {
                string prefix = freqPart.Substring(0, i + 1);
                var ftPre = new FormattedText(
                    prefix,
                    CultureInfo.CurrentCulture,
                    FlowDirection.LeftToRight,
                    typeface,
                    freqTb.FontSize,
                    Brushes.Transparent,
                    ppd);
                if (pos.X < ftPre.Width)
                {
                    charIdx = i;
                    break;
                }
                charIdx = i;
            }

            char c = freqPart[charIdx];
            if (!char.IsDigit(c))
            {
                // Over '.' or other separator: use the digit immediately to the left (if any)
                int leftDigitIdx = -1;
                for (int j = charIdx - 1; j >= 0; j--)
                {
                    if (char.IsDigit(freqPart[j]))
                    {
                        leftDigitIdx = j;
                        break;
                    }
                }
                if (leftDigitIdx >= 0)
                {
                    charIdx = leftDigitIdx;
                }
                else
                {
                    // no digit to left, use default step
                    goto applyDelta;
                }
            }

            // Count digits strictly to the right of this one (determines the 10^power)
            int digitsToRight = 0;
            for (int j = charIdx + 1; j < freqPart.Length; j++)
            {
                if (char.IsDigit(freqPart[j]))
                    digitsToRight++;
            }

            step = 1;
            for (int k = 0; k < digitsToRight + digitPowerOffset; k++)
                step *= 10;
            isDigitPosition = true;
        }

    applyDelta:
        long delta = (e.Delta > 0) ? step : -step;
        long current = targetVfo.FrequencyHz;
        long baseFreq = current;
        if (isDigitPosition && step > 0)
        {
            baseFreq = current - (current % step);
        }
        long newFreq = Math.Max(0, baseFreq + delta);

        ViewModel.SetVfoFrequency(targetVfo, newFreq);

        ViewModel.MonitorTextBoxText($" VFO wheel: {tag} digit step {step} new {newFreq}");

        e.Handled = true;
    }

    /// <summary>
    /// Walks up the visual tree from the hit element to see if the mouse is over
    /// an interactive control (Slider, Button, TextBox, CheckBox, etc.).
    /// If so, the global Step wheel must give up and not change VFO A.
    /// </summary>
    private bool IsOverControlThatOwnsWheel(object source)
    {
        if (source is not DependencyObject d) return false;
        DependencyObject current = d;
        while (current != null)
        {
            if (current is Slider ||
                current is Button ||
                current is TextBox ||
                current is CheckBox ||
                current is ListBox)
            {
                return true;
            }
            current = VisualTreeHelper.GetParent(current);
        }
        return false;
    }

    /// <summary>
    /// Global mouse wheel on the Main tab content area ONLY.
    /// Applies ONLY when the mouse is NOT hovering over any control.
    /// Uses the Step value (Step control under CONTROLS) to inc/dec VFO A.
    /// The handler is attached exclusively to the Grid inside the Main TabItem.
    /// </summary>
    /// <summary>Right-click on TUN: switch TUN / AUTO TUN.</summary>
    private void TuneButton_RightClick(object sender, MouseButtonEventArgs e)
    {
        ViewModel?.ToggleAutoTuneMode();
        e.Handled = true;
    }

    /// <summary>VFO row KNOB: the tuning knob window (one at a time).</summary>
    private void KnobButton_Click(object sender, RoutedEventArgs e)
    {
        if (ViewModel != null) TuningKnobWindow.Toggle(this, ViewModel);
    }

    private void MainTab_PreviewMouseWheel(object sender, MouseWheelEventArgs e)
    {
        if (ViewModel == null) return;

        // If over any interactive control (slider, button like Step/Lo/Hi, textbox, checkbox, etc.),
        // give up — do not apply the global step. Let the control handle (or ignore) the wheel.
        object hit = e.OriginalSource ?? Mouse.DirectlyOver;
        if (IsOverControlThatOwnsWheel(hit))
        {
            return;
        }

        long stepHz = ViewModel.GetCurrentStepHz();
        long delta = (e.Delta > 0) ? stepHz : -stepHz;

        // 2026-11-27 (Ron): tune the ACTIVE VFO (was always VFO A, so with VFO B active the radio never moved),
        // and round like the VFO digit wheel: digits below the step go to 0, then one step.
        // XFC (listening on VFO B): the wheel tunes B.
        var vfo = ViewModel.XfcActive ? ViewModel.RadioState.VfoB : ViewModel.RadioState.ActiveVfo;
        if (vfo.FrequencyHz <= 0) { e.Handled = true; return; }
        long current = vfo.FrequencyHz;
        long baseFreq = stepHz > 0 ? current - (current % stepHz) : current;
        long newFreq = Math.Max(0, baseFreq + delta);

        ViewModel.SetVfoFrequency(vfo, newFreq);

        ViewModel.MonitorTextBoxText($" Global wheel (Main tab): VFO {(vfo == ViewModel.RadioState.VfoA ? "A" : "B")} Step={ViewModel.StepLabel} ({stepHz}Hz) freq={newFreq}");

        e.Handled = true;
    }

    private void MainWindow_Loaded(object sender, RoutedEventArgs e)
    {
        if (DataContext is MainViewModel vm)
        {
            vm.MonitorTextBoxText($" MainWindow_Loaded: ActualWidth={ActualWidth} Height={ActualHeight} Left={Left} Top={Top} WindowState={WindowState}");
            vm.RefreshSetupStatus();

            // Optional: launch subsystems automatically (AUTO_START_SERVERS in MSCC_Client.ini).
            // Deferred slightly so the window is visible first; StartAsync is re-entrant-safe.
            // Skipped silently when local COM/audio setup is incomplete (see SetupStatusLine).
            if (vm.AutoStartServers)
            {
                if (vm.LaunchServersOnStart && !vm.CanStartLocalRadioSession)
                {
                    vm.MonitorTextBoxText(
                        " Auto-start skipped — finish COM + operator speaker in Settings, then press Connect");
                }
                else
                {
                    vm.MonitorTextBoxText(" Auto-start servers enabled → starting backend");
                    Dispatcher.BeginInvoke(new Action(() =>
                    {
                        if (DataContext is MainViewModel v && v.AutoStartServers)
                            v.StartRadioService("auto");
                    }), System.Windows.Threading.DispatcherPriority.ApplicationIdle);
                }
            }
        }

        // Force visible + foreground (harmless if already done in App). Helps with multi-monitor / activation edge cases.
        // Note: we no longer force WindowState=Normal here because RestoreWindowPlacement() in the ctor
        // may have set a saved Normal/Maximized state.
        try
        {
            if (Left < -10000 || Top < -10000) { Left = 100; Top = 100; } // recover off-screen
            this.Activate();
            this.Focus();
            this.Topmost = true;
            this.Topmost = false; // flash to top without staying on top
            this.BringIntoView();
        }
        catch (Exception ex)
        {
            if (DataContext is MainViewModel vm2) vm2.MonitorTextBoxText($" Loaded force-visible error: {ex.Message}");
        }

        // Ensure band highlight + radio-model gray-out + GEN list after layout.
        // Restore Proficio/Geminus from INI (RADIO_MODEL) so HF/LF waterfall banks match.
        Dispatcher.BeginInvoke(() =>
        {
            RestoreRadioModelFromSettings();
            ApplyRadioModelBandGating();
            SyncGenButtonForRadioModel(retuneIfOnGen: false);
        });
    }

    /// <summary>Apply sticky RADIO_MODEL (Proficio / Geminus) to band gating and the waterfall bank.</summary>
    private void RestoreRadioModelFromSettings()
    {
        bool geminus = SpectrumWaterfallSettings.RadioModelIsGeminus;
        _isGeminus = geminus;
        if (ViewModel != null)
            ViewModel.IsGeminusRadioModel = geminus;
        // Live waterfall already loaded from the matching bank in SpectrumWaterfallSettings.Load()
        SpectrumWaterfallSettings.ApplyLiveWaterfallToRenderer();
    }

    private void MainWindow_Closing(object? sender, CancelEventArgs e)
    {
        if (_exiting)
            return;
        _exiting = true;
        // Before anything closes the reporter: keep its open state for the next start (2026-12-10).
        FreeDvReporterWindow.AppClosing = true;
        // 12.11.5: remember RADE on this PC, before anything turns Remote off
        try { ViewModel?.SaveRadeOnAtClose(); } catch { /* best-effort */ }
        try
        {
            MSCC.Core.Logging.DebugMonitor.MonitorTextBoxText(" === MainWindow_Closing (X button / Alt+F4 / system close) ===");
            if (DataContext is MainViewModel vm)
            {
                // Unsubscribe cal handlers
                vm.RadioService.CalProgressReported -= OnCalProgressReported;
                vm.RadioService.CalStatusReported -= OnCalStatusReported;
                vm.RadioService.CalAbortStateReported -= OnCalAbortStateReported;
                vm.RadioService.CalDeltaReported -= OnCalDeltaReported;
                vm.RadioService.CalPpmReported -= OnCalPpmReported;
                vm.RadioService.CalResultReported -= OnCalResultReported;

                vm.FirmwarePersonalityFromRadio -= OnFirmwarePersonalityFromRadio;
                vm.FrequencyReportedForConnectSafety -= OnFrequencyReportedForConnectSafety;
                vm.PropertyChanged -= OnViewModelPropertyChanged;

                if (_freqCalInProgress)
                {
                    vm.MonitorTextBoxText(" Freq Cal: close during AUTO/CHECK — run is aborted");
                    try { vm.RadioService.AbortCalibrationAsync().GetAwaiter().GetResult(); }
                    catch (Exception abortEx) { vm.MonitorTextBoxText($" Freq Cal: abort on close: {abortEx.Message}"); }
                }
                if (_freqCalTabActive || _freqCalRestorePending)
                    vm.LeaveFreqCalForShutdown();
                vm.StopCalTabsBeforeDisconnect();
                vm.SaveCurrentVfoBRecord();

                // X = Disconnect first (2026-11-28, Ron): remote receive audio off + server back to its
                // own audio, split off, "I'm leaving". Dispose below then finds the service already stopped.
                if (vm.IsRadioRunning)
                    vm.StopRadioService("window close");

                vm.MonitorTextBoxText(
                    " MainWindow_Closing: Dispose VM (STOP only if this client launched backends; connect-only leaves servers running)");
                vm.Dispose();
                vm.MonitorTextBoxText(" MainWindow_Closing: VM Dispose returned. MSCC client exiting.");
            }
            else
            {
                MSCC.Core.Logging.DebugMonitor.MonitorTextBoxText(" MainWindow_Closing: no ViewModel in DataContext; doing direct service stop if possible");
            }

            // Persist window position/size/state so next launch restores it
            SaveWindowPlacement();
        }
        catch (Exception ex)
        {
            try
            {
                MSCC.Core.Logging.DebugMonitor.MonitorTextBoxText($" MainWindow_Closing cleanup exception (non-fatal): {ex.Message}");
            }
            catch { }
        }
        // Do not set e.Cancel. Allow normal close after our cleanup.
        // Owned/hidden Remote AF windows must not keep the process in Task Manager.
        try
        {
            foreach (Window w in Application.Current.Windows.Cast<Window>().ToArray())
            {
                if (!ReferenceEquals(w, this))
                {
                    try { w.Close(); } catch { /* ignore */ }
                }
            }
        }
        catch { /* ignore */ }
        try { Application.Current.Shutdown(); } catch { /* ignore */ }
    }

    private void RestoreWindowPlacement()
    {
        // Access triggers static ctor Load() which populates the Window* values from MSCC_Client.ini (client settings file).
        bool hasPosition = !double.IsNaN(SpectrumWaterfallSettings.WindowLeft) && !double.IsNaN(SpectrumWaterfallSettings.WindowTop);
        bool hasSize = !double.IsNaN(SpectrumWaterfallSettings.WindowWidth) && !double.IsNaN(SpectrumWaterfallSettings.WindowHeight);

        var virtualScreen = new Rect(
            SystemParameters.VirtualScreenLeft,
            SystemParameters.VirtualScreenTop,
            SystemParameters.VirtualScreenWidth,
            SystemParameters.VirtualScreenHeight);

        bool restored = false;

        if (hasPosition || hasSize)
        {
            double left = hasPosition ? SpectrumWaterfallSettings.WindowLeft : Left;
            double top = hasPosition ? SpectrumWaterfallSettings.WindowTop : Top;
            double width = hasSize ? SpectrumWaterfallSettings.WindowWidth : Width;
            double height = hasSize ? SpectrumWaterfallSettings.WindowHeight : Height;

            var candidate = new Rect(left, top, width, height);

            if (virtualScreen.IntersectsWith(candidate))
            {
                if (hasPosition)
                {
                    Left = SpectrumWaterfallSettings.WindowLeft;
                    Top = SpectrumWaterfallSettings.WindowTop;
                }
                if (hasSize)
                {
                    Width = SpectrumWaterfallSettings.WindowWidth;
                    Height = SpectrumWaterfallSettings.WindowHeight;
                }
                restored = true;
            }
            // else: saved position is off-screen (e.g. monitor removed); fall through to center
        }

        if (!restored)
        {
            // First run (no saved or invalid) or off-screen saved: center using the (XAML or restored-size) dimensions.
            // This gives the previous "CenterScreen" feel on initial launch while still allowing saved user positions to be honored.
            double w = Width;
            double h = Height;
            Left = virtualScreen.Left + (virtualScreen.Width - w) / 2;
            Top = virtualScreen.Top + (virtualScreen.Height - h) / 2;
        }

        // Apply persisted window state (Maximized is useful; Minimized on launch is not, so map it to Normal).
        if (SpectrumWaterfallSettings.WindowState == WindowState.Maximized)
        {
            WindowState = WindowState.Maximized;
        }
        else if (SpectrumWaterfallSettings.WindowState == WindowState.Minimized)
        {
            WindowState = WindowState.Normal;
        }
        // else Normal (or unparsable) -> leave as Normal (XAML default + our size/pos already applied).
    }

    private void SaveWindowPlacement()
    {
        // Only save the normal bounds; maximized state is saved separately
        if (WindowState == WindowState.Normal)
        {
            SpectrumWaterfallSettings.WindowLeft = Left;
            SpectrumWaterfallSettings.WindowTop = Top;
            SpectrumWaterfallSettings.WindowWidth = Width;
            SpectrumWaterfallSettings.WindowHeight = Height;
        }

        SpectrumWaterfallSettings.WindowState = WindowState;
        SpectrumWaterfallSettings.Save();
    }

    private async void SaveSettings_Click(object sender, RoutedEventArgs e)
    {
        if (ViewModel == null)
            return;
        if (!ViewModel.IsRadioRunning || !ViewModel.IsConnected
            || !MainViewModel.TryParseFirmwareMajor(ViewModel.FirmwareVersion, out int major)
            || !CalPark.TryLineFromMajor(major, out string line))
        {
            MessageBox.Show(this,
                "Connect the radio first so MSCC knows which radio these files belong to.",
                "Save settings",
                MessageBoxButton.OK,
                MessageBoxImage.Warning);
            return;
        }

        try
        {
            await ViewModel.RadioService.ParkCalSettingsAsync();
        }
        catch (Exception ex)
        {
            MessageBox.Show(this,
                "Could not ask the host to park the calibration files.\n\n" + ex.Message,
                "Save settings",
                MessageBoxButton.OK,
                MessageBoxImage.Warning);
            return;
        }

        MessageBox.Show(this,
            "The host was asked to park live cal for " + line + ".\n\nThe parked files stay on the connected host.",
            "Save settings",
            MessageBoxButton.OK,
            MessageBoxImage.Information);
    }

    /// <summary>
    /// Settings → Reset configuration: settings only, what the operator made is kept (see
    /// <see cref="ConfigReset"/>). Calibration has its own buttons (TX IQ RESET ALL, FREQ CAL RESET).
    /// Then the app closes.
    /// </summary>
    private void SettingsConfigReset_Click(object sender, RoutedEventArgs e)
    {
        var result = MessageBox.Show(
            "This resets the MSCC client settings (screen, audio, COM port, colours) under:\n\n" +
            $"  {ConfigBootstrap.ConfigDirectory}\n\n" +
            "Kept: favorites, band stacks, your own skins, remote audio setups, all calibration\n" +
            "(with the Save settings copies), recordings and logs.\n" +
            "To reset calibration, use its own reset button (TX IQ RESET ALL, FREQ CAL RESET).\n\n" +
            "MSCC will close and you should start it again.\n\nContinue?",
            "Reset configuration to defaults",
            MessageBoxButton.YesNo,
            MessageBoxImage.Warning,
            MessageBoxResult.No);

        if (result != MessageBoxResult.Yes)
            return;

        try
        {
            // Stop first: servers started by MSCC write their own settings files when they stop.
            if (ViewModel?.IsRadioRunning == true)
                ViewModel.StopRadioService("reset configuration");
            var failed = ConfigReset.Run(ConfigBootstrap.ConfigDirectory, ConfigBootstrap.InstallInitFilesDirectory);
            MSCC.Core.Logging.DebugMonitor.MonitorTextBoxText(
                " Reset configuration done" + (failed.Count > 0 ? ", not reset: " + string.Join(", ", failed) : ""));

            MessageBox.Show(
                (failed.Count > 0
                    ? "Configuration reset, except these files, which another program is using:\n\n  " +
                      string.Join("\n  ", failed)
                    : "Configuration reset complete.") +
                "\n\nMSCC will now close. Start MSCC again.",
                "Reset complete",
                MessageBoxButton.OK,
                failed.Count > 0 ? MessageBoxImage.Warning : MessageBoxImage.Information);

            Application.Current.Shutdown();
        }
        catch (Exception ex)
        {
            MSCC.Core.Services.ConfigFile.ResumeWrites();
            MessageBox.Show(
                "Configuration reset failed:\n\n" + ex.Message,
                "Reset failed",
                MessageBoxButton.OK,
                MessageBoxImage.Error);
        }
    }

    /// <summary>
    /// Applies (or clears) the "active/selected" visual state on the band button whose band matches
    /// RadioState.CurrentBand. Active band uses themed darker selected brushes (not TX alert red).
    /// </summary>
    private void UpdateBandButtonVisuals()
    {
        if (ViewModel == null) return;
        UpdateBandStackMarks();
        var panel = this.FindName("BandButtonsPanel") as StackPanel;
        if (panel == null) return;

        string current = (ViewModel.RadioState.CurrentBand ?? string.Empty).Trim().ToLowerInvariant();

        // Sync label from freq only on transition into gen (rotation while on gen manages its own label).
        if (current == "gen" && _previousBand != "gen")
            UpdateGenButtonFromCurrentFreq();

        Brush? selBg = Resources["UiButtonSelectedBrush"] as Brush;
        Brush? selBorder = Resources["UiButtonSelectedBorderBrush"] as Brush;

        foreach (var child in panel.Children)
        {
            if (child is not Button btn) continue;

            string? tagStr = btn.Tag?.ToString();
            bool isActive = false;

            if (!string.IsNullOrWhiteSpace(tagStr) && long.TryParse(tagStr, out long freq))
            {
                string bname = GetBandNameForFreq(freq); // e.g. "40m"
                if (btn.Name == "GenBandButton")
                    bname = "gen";
                isActive = bname.Equals(current, StringComparison.OrdinalIgnoreCase);
            }

            // Disabled: clear local brushes so IsEnabled=False gray style shows.
            // Active: darker themed selected face. Inactive: clear so MsccGoldButtonStyle applies.
            if (!btn.IsEnabled)
            {
                btn.ClearValue(Control.BackgroundProperty);
                btn.ClearValue(Control.BorderBrushProperty);
                btn.ClearValue(Control.ForegroundProperty);
                btn.BorderThickness = new Thickness(1);
                btn.FontWeight = FontWeights.Bold;
            }
            else if (isActive && selBg != null && selBorder != null)
            {
                btn.Background = selBg;
                btn.BorderBrush = selBorder;
                btn.BorderThickness = new Thickness(1);
                btn.Foreground = Brushes.White;
                btn.FontWeight = FontWeights.Bold;
            }
            else
            {
                btn.ClearValue(Control.BackgroundProperty);
                btn.ClearValue(Control.BorderBrushProperty);
                btn.ClearValue(Control.ForegroundProperty);
                btn.BorderThickness = new Thickness(1);
                btn.FontWeight = FontWeights.Bold;
            }
        }

        _previousBand = current;
    }

    private static string GetBandNameForFreq(long freq)
    {
        // Keep in sync with MainViewModel.GetBandNameForFrequency
        return MainViewModel.GetBandNameForFrequency(freq);
    }

    private void UpdateGenButtonFromCurrentFreq()
    {
        var btn = this.FindName("GenBandButton") as Button;
        if (btn == null || ViewModel == null) return;

        var opts = GetActiveGenOptions();
        long freq = ViewModel.RadioState.ActiveVfo.FrequencyHz;

        for (int i = 0; i < opts.Length; i++)
        {
            if (opts[i].Freq == freq)
            {
                _genIndex = i;
                btn.Content = opts[i].Label;
                btn.Tag = freq.ToString();
                _currentGenLabel = opts[i].Label;
                ViewModel.CurrentGenSub = _currentGenLabel;
                return;
            }
        }

        // Proficio: unmatched → USER. Geminus: only fixed cal carriers — leave first if no match.
        if (!IsGeminusModelSelected())
        {
            int userIdx = Array.FindIndex(opts, o => o.Label == "USER");
            if (userIdx < 0) userIdx = opts.Length - 1;
            _genIndex = userIdx;
            btn.Content = "USER";
            btn.Tag = freq.ToString();
            _currentGenLabel = "USER";
            ViewModel.CurrentGenSub = _currentGenLabel;
        }
        else
        {
            _genIndex = 0;
            btn.Content = opts[0].Label;
            btn.Tag = opts[0].Freq.ToString();
            _currentGenLabel = opts[0].Label;
            ViewModel.CurrentGenSub = _currentGenLabel;
        }
    }

    // Freq Cal (manual / auto / check)
    private bool _freqCalManualMode = false;
    private bool _freqCalInProgress = false;
    /// <summary>True while AUTO sweep is running (vs CHECK-only).</summary>
    private bool _freqCalIsAuto = false;
    private readonly FreqCal _freqCal = new();
    private bool _freqCalAskToStore;            // AUTO is measuring; the question comes with the result
    private DispatcherTimer? _freqCalProgressTimer;
    private bool _freqCalAbortDrainPending;
    private DispatcherTimer? _freqCalAbortDrainTimer;
    private const string FreqCalStoppedWaitText = "STOPPED — wait…";
    private int _lastCalDelta = 0;
    private bool _freqCalHaveDelta;

    // Manual PPM, in hundredths of a ppm. An older server knows whole ppm only (and never reports the ppm).
    private const int FreqCalManualPpmMin = -10000;
    private const int FreqCalManualPpmMax = 10000;
    private bool _freqCalFineSteps;
    private int? _freqCalRadioPpm;
    private const int FreqCalManualPpmMinIntervalMs = 300;
    private int _freqCalManualPpm;
    private int _freqCalManualPpmLastSent = int.MinValue;
    private DateTime _freqCalManualPpmLastSendUtc = DateTime.MinValue;
    private DispatcherTimer? _freqCalManualPpmTimer;

    // GEN band rotation — Proficio: WWV/RWM/USER; Geminus: LF frequency-cal carriers
    private readonly (string Label, long Freq)[] _genOptionsProficio = new[]
    {
        ("WWV1", 5_000_000L),
        ("WWV2", 10_000_000L),
        ("WWV3", 15_000_000L),
        ("WWV4", 20_000_000L),
        ("RWM1", 4_996_000L),
        ("RWM2", 9_996_000L),
        ("RWM3", 14_996_000L),
        ("USER", 10_000_000L),
    };

    /// <summary>Geminus GEN: frequency-calibration reference carriers (kHz labels on the button).</summary>
    private readonly (string Label, long Freq)[] _genOptionsGeminus = new[]
    {
        ("198", 198_000L),
        ("660", 660_000L),
        ("880", 880_000L),
    };

    private int _genIndex = 7;
    private string _currentGenLabel = "USER";
    private string _previousBand = "";

    private void FreqCalManualButton_Click(object sender, RoutedEventArgs e)
    {
        if (ViewModel == null) return;

        if (!_freqCalManualMode)
        {
            // Enter manual mode, like original Set_Calibration
            FreqCalStatusLabel.Text = "MANUAL CALIBRATION";
            FreqCalStatusLabel.Foreground = new SolidColorBrush(Color.FromRgb(0x00, 0xFF, 0xAA));

            _freqCalFineSteps = false;     // set when the server reports the ppm
            ResetFreqCalManualPpmUi(sendToRadio: false);
            SetFreqCalManualPpmButtonsEnabled(true);

            // Disable other buttons during manual
            FreqCalAutoButton.IsEnabled = false;
            FreqCalCheckButton.IsEnabled = false;
            FreqCalResetButton.IsEnabled = false;

            // Send force calibration (as in original)
            _ = ViewModel.RadioService.SetForceCalibrationAsync(true);

            _freqCalManualMode = true;
            ViewModel?.MonitorTextBoxText(" Freq Cal: Entered MANUAL mode");
        }
        else
        {
            // Flush any pending rate-limited PPM before accept/reject
            FlushFreqCalManualPpmPending(force: true);

            // Exit manual, ask to accept like original
            FreqCalAutoButton.IsEnabled = !_freqCalAbortDrainPending;
            FreqCalCheckButton.IsEnabled = !_freqCalAbortDrainPending;
            FreqCalResetButton.IsEnabled = true;
            SetFreqCalManualPpmButtonsEnabled(false);

            FreqCalStatusLabel.Foreground = Brushes.White;

            _ = ViewModel.RadioService.SetForceCalibrationAsync(false);

            // Simple accept dialog
            var result = MessageBox.Show("ACCEPT THIS MANUAL CALIBRATION SETTING?", "MSCC", MessageBoxButton.YesNo, MessageBoxImage.Question);
            if (result == MessageBoxResult.Yes)
            {
                _ = ViewModel.RadioService.SetCalibrationFinishedAsync(true);
                FreqCalStatusLabel.Text = "MANUAL CALIBRATED";
                _freqCalResetPendingAuto = false;
            }
            else
            {
                _ = ViewModel.RadioService.SetCalibrationFinishedAsync(false);
                FreqCalStatusLabel.Text = "NOT CALIBRATED";
            }

            _freqCalManualMode = false;
            ClearFreqCalRunningHint();
            ResetFreqCalManualPpmUi(sendToRadio: false);
            ViewModel?.MonitorTextBoxText(" Freq Cal: Exited MANUAL mode");
        }
    }

    private void FreqCalPPMMinus_Click(object sender, RoutedEventArgs e) => StepFreqCalManualPpm(-1);

    private void FreqCalPPMPlus_Click(object sender, RoutedEventArgs e) => StepFreqCalManualPpm(+1);

    private void StepFreqCalManualPpm(int delta)
    {
        if (!_freqCalManualMode || ViewModel == null) return;

        int step = _freqCalFineSteps && (Keyboard.Modifiers & ModifierKeys.Control) == 0 ? 5 : 100;
        int next = Math.Clamp(_freqCalManualPpm + delta * step, FreqCalManualPpmMin, FreqCalManualPpmMax);
        if (next == _freqCalManualPpm) return;

        _freqCalManualPpm = next;
        if (FreqCalPPMValue != null)
            FreqCalPPMValue.Text = FreqCalPpmText(_freqCalManualPpm);

        // UI updates immediately; radio is rate-limited (each step = USB cal + dual LO retune).
        ScheduleFreqCalManualPpmSend();
    }

    private void ResetFreqCalManualPpmUi(bool sendToRadio)
    {
        _freqCalManualPpm = 0;
        _freqCalManualPpmLastSent = int.MinValue;
        if (FreqCalPPMValue != null)
            FreqCalPPMValue.Text = "0";
        StopFreqCalManualPpmTimer();
        if (sendToRadio && ViewModel != null)
            _ = ViewModel.RadioService.SetCalSetCoarseAsync(0);
    }

    private void SetFreqCalManualPpmButtonsEnabled(bool enabled)
    {
        if (FreqCalPPMMinus != null) FreqCalPPMMinus.IsEnabled = enabled;
        if (FreqCalPPMPlus != null) FreqCalPPMPlus.IsEnabled = enabled;
    }

    private void ScheduleFreqCalManualPpmSend()
    {
        var elapsed = (DateTime.UtcNow - _freqCalManualPpmLastSendUtc).TotalMilliseconds;
        if (elapsed >= FreqCalManualPpmMinIntervalMs)
        {
            FlushFreqCalManualPpmPending(force: true);
            return;
        }

        // Coalesce rapid clicks: one send of the latest value after the interval.
        if (_freqCalManualPpmTimer == null)
        {
            _freqCalManualPpmTimer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(50) };
            _freqCalManualPpmTimer.Tick += (_, _) =>
            {
                var wait = (DateTime.UtcNow - _freqCalManualPpmLastSendUtc).TotalMilliseconds;
                if (wait >= FreqCalManualPpmMinIntervalMs)
                    FlushFreqCalManualPpmPending(force: true);
            };
        }
        if (!_freqCalManualPpmTimer.IsEnabled)
            _freqCalManualPpmTimer.Start();
    }

    private void FlushFreqCalManualPpmPending(bool force)
    {
        if (!force && (DateTime.UtcNow - _freqCalManualPpmLastSendUtc).TotalMilliseconds < FreqCalManualPpmMinIntervalMs)
            return;

        StopFreqCalManualPpmTimer();

        if (ViewModel == null || !_freqCalManualMode)
            return;
        if (_freqCalManualPpm == _freqCalManualPpmLastSent)
            return;

        int val = _freqCalManualPpm;
        _freqCalManualPpmLastSent = val;
        _freqCalManualPpmLastSendUtc = DateTime.UtcNow;
        if (_freqCalFineSteps)
            _ = ViewModel.RadioService.SetCalSetFineAsync(val);
        else
            _ = ViewModel.RadioService.SetCalSetCoarseAsync(val / 100);
        ViewModel.MonitorTextBoxText($" Freq Cal: MANUAL shift {FreqCalPpmText(val)} ppm");
    }

    private void StopFreqCalManualPpmTimer()
    {
        if (_freqCalManualPpmTimer != null && _freqCalManualPpmTimer.IsEnabled)
            _freqCalManualPpmTimer.Stop();
    }

    private void FreqCalAutoButton_Click(object sender, RoutedEventArgs e)
    {
        if (ViewModel == null) return;
        if (_freqCalAbortDrainPending)
        {
            ViewModel.MonitorTextBoxText(" Freq Cal: AUTO ignored, abort drain pending");
            return;
        }
        if (_freqCalManualMode)
        {
            MessageBox.Show("EXIT MANUAL CALIBRATION BEFORE RUNNING AUTO.", "MSCC",
                            MessageBoxButton.OK, MessageBoxImage.Asterisk);
            return;
        }
        if (_freqCalInProgress)
        {
            MessageBox.Show("FREQUENCY CALIBRATION IN PROGRESS.", "MSCC",
                            MessageBoxButton.OK, MessageBoxImage.Asterisk);
            return;
        }

        ResetFreqCalVisuals("");
        long freqHz = ViewModel.RadioState.ActiveVfo.FrequencyHz;
        if (!FreqCal.IsKnownCarrier(freqHz) &&
            MessageBox.Show(FreqCal.StationQuestion(freqHz), "MSCC", MessageBoxButton.YesNo, MessageBoxImage.Question,
                            MessageBoxResult.No) != MessageBoxResult.Yes)
        {
            ViewModel.MonitorTextBoxText($" Freq Cal: AUTO cancelled, {freqHz} Hz is not a known station");
            return;
        }

        SetFreqCalCwFilterAndPitch();
        ViewModel.MonitorTextBoxText($" Freq Cal: AUTO started, f={freqHz}");
        StartFreqCalMeasurement(auto: true);
    }

    /// <summary>200 Hz filter and 600 Hz pitch: older servers listen at 600 Hz only.</summary>
    private void SetFreqCalCwFilterAndPitch()
    {
        if (ViewModel == null) return;
        if (ViewModel.CwFilterIndex != 2)
            ViewModel.CwFilterIndex = 2;
        if (ViewModel.CwPitchIndex != 1)
            ViewModel.CwPitchIndex = 1;
    }

    /// <summary>AUTO and CHECK both measure without changing anything. AUTO then asks to store the result.</summary>
    private void StartFreqCalMeasurement(bool auto)
    {
        SetFreqCalControlsEnabled(false);
        SetFreqCalRunActive(true);
        _freqCalIsAuto = auto;
        _freqCalAskToStore = auto;
        _freqCal.Clear();
        ResetFreqCalVisuals(auto ? "MEASURING\r\n!WAIT!" : "CHECKING\r\n!WAIT!");
        ShowFreqCalRunningHint(": about 5 seconds");
        StartFreqCalProgressTimer();
        _ = SendFreqCalAsync(auto ? "AUTO" : "CHECK", async radio =>
        {
            await radio.SetCalLooseAsync(true).ConfigureAwait(true);        // for older servers
            await radio.SetCalCheckAsync(true).ConfigureAwait(true);
        });
    }

    /// <summary>An older server cannot store a CHECK: it measures again in steps (70 s) and stores that.</summary>
    private void StartFreqCalOldAuto(bool coarse)
    {
        int freqHz = (int)Math.Clamp(ViewModel?.RadioState.ActiveVfo.FrequencyHz ?? 0, 0, int.MaxValue);
        SetFreqCalControlsEnabled(false);
        SetFreqCalRunActive(true);
        _freqCalIsAuto = true;
        _freqCalAskToStore = false;
        ResetFreqCalVisuals("RUNNING\r\n!WAIT!");
        ShowFreqCalRunningHint();
        // In this order: loose, not check-only, mode, start
        _ = SendFreqCalAsync("AUTO", async radio =>
        {
            await radio.SetCalLooseAsync(true).ConfigureAwait(true);
            await radio.SetCalCheckAsync(false).ConfigureAwait(true);
            await radio.SetCalModeAsync(coarse ? 0 : 1).ConfigureAwait(true);
            await radio.StartCalibrateAsync(freqHz).ConfigureAwait(true);
        });
    }

    private async System.Threading.Tasks.Task SendFreqCalAsync(string what, Func<IRadioService, System.Threading.Tasks.Task> send)
    {
        if (ViewModel == null) return;
        try
        {
            await send(ViewModel.RadioService).ConfigureAwait(true);
            ViewModel.MonitorTextBoxText($" Freq Cal: {what} commands sent");
        }
        catch (Exception ex)
        {
            SetFreqCalRunActive(false);
            _freqCalIsAuto = false;
            _freqCalAskToStore = false;
            SetFreqCalControlsEnabled(true);
            if (FreqCalStatusLabel != null)
            {
                FreqCalStatusLabel.Text = what + " FAILED";
                FreqCalStatusLabel.Foreground = FreqCalFailBrush;
            }
            ClearFreqCalRunningHint();
            ViewModel.MonitorTextBoxText($" Freq Cal: {what} send error: {ex.Message}");
            CompleteFreqCalRestoreIfPending();
        }
    }

    /// <summary>AUTO has measured: ask, then let the server store it.</summary>
    private async void AskToStoreFreqCal(int status)
    {
        await System.Threading.Tasks.Task.Delay(200);       // the whole Hz of an older server come after the status
        if (_freqCalInProgress) return;
        bool good = status == 1 && (_freqCal.Reason ?? 0) == 0;
        MessageBoxResult answer = MessageBoxResult.No;
        if (!_freqCalTabActive || ViewModel == null)
            good = false;                                   // tab left meanwhile: nothing is stored
        else if (!_freqCal.FromNewServer)
            answer = MessageBox.Show(
                (good ? $"The radio is about {_lastCalDelta} Hz off."
                      : "No carrier found within 50 Hz. Search 250 Hz up and down?") +
                "\r\n\r\nThis server measures once more to correct the radio, which takes about 70 seconds. Go ahead?",
                "MSCC", MessageBoxButton.YesNo, MessageBoxImage.Question);
        else if (good && !_freqCal.AlreadyCorrect(_freqCalRadioPpm))
            answer = MessageBox.Show(_freqCal.StoreQuestion(ViewModel.RadioState.ActiveVfo.FrequencyHz, _freqCalRadioPpm),
                "MSCC", MessageBoxButton.YesNo, MessageBoxImage.Question);

        if (answer == MessageBoxResult.Yes && _freqCalTabActive && ViewModel != null && !_freqCalInProgress)
        {
            ViewModel.MonitorTextBoxText(" Freq Cal: AUTO result accepted");
            if (!_freqCal.FromNewServer)
            {
                StartFreqCalOldAuto(coarse: !good);
                return;
            }
            SetFreqCalRunActive(true);
            _freqCalIsAuto = true;
            FreqCalStatusLabel.Text = "STORING";
            _ = SendFreqCalAsync("AUTO", radio => radio.StoreCalCheckAsync());
            return;
        }

        SetFreqCalControlsEnabled(true);
        if (FreqCalStatusLabel != null)
        {
            string detail = good ? _freqCal.Detail(false, _lastCalDelta, _freqCalRadioPpm) : _freqCal.FailText();
            FreqCalStatusLabel.Text = ((_freqCal.AlreadyCorrect(_freqCalRadioPpm) ? "ALREADY CORRECT" : good ? "NOT CHANGED" : "AUTO FAILED") + (good ? FreqCal.Gap : "\r\n") + detail).TrimEnd();
            FreqCalStatusLabel.Foreground = good ? FreqCalIdleBrush : FreqCalFailBrush;
        }
        ViewModel?.MonitorTextBoxText(" Freq Cal: AUTO ended, nothing stored");
        CompleteFreqCalRestoreIfPending();
    }

    private void OnCalResultReported(int sub, int value)
    {
        if (!Dispatcher.CheckAccess())
        {
            Dispatcher.BeginInvoke(() => OnCalResultReported(sub, value));
            return;
        }
        _freqCal.Report(sub, value);
    }

    /// <summary>The bar follows the 5 s of a measurement. An older server sends its own steps, see OnCalProgressReported.</summary>
    private void StartFreqCalProgressTimer()
    {
        if (_freqCalProgressTimer == null)
        {
            _freqCalProgressTimer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(100) };
            _freqCalProgressTimer.Tick += (_, _) =>
            {
                if (!_freqCalInProgress || FreqCalProgress.Value >= 96) _freqCalProgressTimer.Stop();
                else FreqCalProgress.Value += 2;
            };
        }
        _freqCalProgressTimer.Start();
    }

    private void FreqCalCheckButton_Click(object sender, RoutedEventArgs e)
    {
        if (ViewModel == null) return;
        if (_freqCalAbortDrainPending)
        {
            ViewModel.MonitorTextBoxText(" Freq Cal: CHECK ignored, abort drain pending");
            return;
        }
        if (_freqCalResetPendingAuto)
        {
            var warn = MessageBox.Show(
                "Calibration was reset. Run AUTO first.\n\nClick OK to run CHECK anyway, or Cancel.",
                "MSCC",
                MessageBoxButton.OKCancel,
                MessageBoxImage.Warning);
            if (warn != MessageBoxResult.OK)
                return;
        }
        if (_freqCalInProgress)
        {
            MessageBox.Show("FREQUENCY CALIBRATION IN PROGRESS.", "MSCC",
                            MessageBoxButton.OK, MessageBoxImage.Asterisk);
            return;
        }

        SetFreqCalCwFilterAndPitch();
        ViewModel.MonitorTextBoxText(" Freq Cal: CHECK started");
        StartFreqCalMeasurement(auto: false);
    }

    /// <summary>
    /// Zero progress, delta, and status/CHECK appearance so a prior all-green run does not linger.
    /// </summary>
    private void ResetFreqCalVisuals(string statusText)
    {
        _freqCalProgressSteps = 0;
        if (FreqCalProgress != null)
            FreqCalProgress.Value = 0;
        _lastCalDelta = 0;
        _freqCalHaveDelta = false;
        if (FreqCalStatusLabel != null)
        {
            FreqCalStatusLabel.Text = statusText;
            bool idle = string.IsNullOrEmpty(statusText) ||
                        statusText.Equals("RESET", StringComparison.OrdinalIgnoreCase) ||
                        statusText.StartsWith("STOPPED", StringComparison.OrdinalIgnoreCase);
            FreqCalStatusLabel.Foreground = idle ? FreqCalIdleBrush : FreqCalBusyBrush;
        }
    }

    private const string FreqCalRunningHintText =
        "Don't change tabs or settings until it finishes.";

    private void ShowFreqCalRunningHint(string time = "")
    {
        if (FreqCalRunningHint == null) return;
        FreqCalRunningHint.Text = "Measuring" + time + ". " + FreqCalRunningHintText;
        FreqCalRunningHint.Visibility = Visibility.Visible;
    }

    private void ClearFreqCalRunningHint()
    {
        if (FreqCalRunningHint == null) return;
        FreqCalRunningHint.Text = "";
        FreqCalRunningHint.Visibility = Visibility.Collapsed;
    }

    /// <summary>A CHECK/AUTO that outlived the tab restores the entry mode when it ends.</summary>
    private void CompleteFreqCalRestoreIfPending()
    {
        if (!_freqCalRestorePending || _freqCalTabActive) return;
        _freqCalRestorePending = false;
        ViewModel?.LeaveFreqCalTab();
    }

    /// <summary>Disable/enable FREQ CAL action buttons during a running sweep.</summary>
    private void SetFreqCalControlsEnabled(bool enabled)
    {
        bool sweep = enabled && !_freqCalAbortDrainPending;
        if (FreqCalResetButton != null) FreqCalResetButton.IsEnabled = enabled;
        if (FreqCalAutoButton != null) FreqCalAutoButton.IsEnabled = sweep;
        if (FreqCalCheckButton != null) FreqCalCheckButton.IsEnabled = sweep;
        if (FreqCalManualButton != null) FreqCalManualButton.IsEnabled = enabled;
        // PPM ± only when manual mode and not in an auto/check sweep
        SetFreqCalManualPpmButtonsEnabled(enabled && _freqCalManualMode);
    }

    /// <summary>Sets _freqCalInProgress and STOP enabled together.</summary>
    private void SetFreqCalRunActive(bool active)
    {
        _freqCalInProgress = active;
        if (FreqCalStopButton != null)
            FreqCalStopButton.IsEnabled = active;
    }

    private async System.Threading.Tasks.Task AbortFreqCalRunBestEffort()
    {
        if (ViewModel == null) return;
        try
        {
            await ViewModel.RadioService.AbortCalibrationAsync();
        }
        catch (Exception ex)
        {
            ViewModel.MonitorTextBoxText($" Freq Cal: abort failed: {ex.Message}");
        }
    }

    private async void FreqCalStopButton_Click(object sender, RoutedEventArgs e)
    {
        if (ViewModel == null || !_freqCalInProgress || _freqCalAbortDrainPending) return;
        ViewModel.MonitorTextBoxText(
            _freqCalIsAuto ? " Freq Cal: STOP pressed during AUTO" : " Freq Cal: STOP pressed during CHECK");
        // Arm before the abort send. A localhost drain-done can arrive before this method continues.
        _freqCalAbortDrainPending = true;
        await AbortFreqCalRunBestEffort();
        bool stillWaiting = _freqCalAbortDrainPending;
        ResetFreqCalSessionOnStop();
        if (stillWaiting)
            BeginFreqCalAbortDrain();
    }

    private void BeginFreqCalAbortDrain()
    {
        _freqCalAbortDrainPending = true;
        ResetFreqCalVisuals(FreqCalStoppedWaitText);
        SetFreqCalControlsEnabled(true);
        if (_freqCalAbortDrainTimer == null)
        {
            _freqCalAbortDrainTimer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(36) };
            _freqCalAbortDrainTimer.Tick += (_, _) =>
            {
                _freqCalAbortDrainTimer?.Stop();
                EndFreqCalAbortDrain("client timeout");
            };
        }
        _freqCalAbortDrainTimer.Stop();
        _freqCalAbortDrainTimer.Start();
        ViewModel?.MonitorTextBoxText(" Freq Cal: STOP - waiting for server drain");
    }

    private void EndFreqCalAbortDrain(string why)
    {
        if (!_freqCalAbortDrainPending) return;
        _freqCalAbortDrainPending = false;
        _freqCalAbortDrainTimer?.Stop();
        if (!_freqCalInProgress && !_freqCalManualMode)
        {
            if (FreqCalAutoButton != null) FreqCalAutoButton.IsEnabled = true;
            if (FreqCalCheckButton != null) FreqCalCheckButton.IsEnabled = true;
        }
        if (FreqCalStatusLabel != null && FreqCalStatusLabel.Text == FreqCalStoppedWaitText)
        {
            FreqCalStatusLabel.Text = "STOPPED";
            FreqCalStatusLabel.Foreground = FreqCalIdleBrush;
        }
        ViewModel?.MonitorTextBoxText($" Freq Cal: drain done ({why})");
    }

    /// <summary>Stop ends a FREQ CAL run in the UI. Mode restore is LeaveFreqCalTab.</summary>
    private void ResetFreqCalSessionOnStop()
    {
        SetFreqCalRunActive(false);
        _freqCalIsAuto = false;
        _freqCalAskToStore = false;
        _freqCalRestorePending = false;
        if (_freqCalManualMode)
        {
            _freqCalManualMode = false;
            SetFreqCalManualPpmButtonsEnabled(false);
            ViewModel?.MonitorTextBoxText(" Freq Cal: Stop during MANUAL — no accept");
        }
        SetFreqCalControlsEnabled(true);
        ClearFreqCalRunningHint();
        ResetFreqCalVisuals("STOPPED");
    }

    private void FreqCalResetButton_Click(object sender, RoutedEventArgs e)
    {
        if (ViewModel != null)
        {
            var res = MessageBox.Show("RESET CALIBRATION?", "MSCC", MessageBoxButton.YesNo);
            if (res == MessageBoxResult.Yes)
            {
                _ = ViewModel.RadioService.SetCalResetAsync(true);
                _freqCalResetPendingAuto = true;
                ResetFreqCalVisuals("RESET");
                ViewModel?.MonitorTextBoxText(" Freq Cal: RESET clicked");
            }
        }
    }

    // --- Freq Cal CHECK progress/status handlers (completes the Check button impl) ---

    private void OnCalProgressReported(int value)
    {
        if (!Dispatcher.CheckAccess())
        {
            Dispatcher.BeginInvoke(() => OnCalProgressReported(value));
            return;
        }
        if (!_freqCalInProgress)
        {
            ViewModel?.MonitorTextBoxText($" Freq Cal: progress {value} ignored (not running)");
            return;
        }
        _freqCalProgressTimer?.Stop();
        _freqCalProgressSteps++;
        if (FreqCalProgress != null)
            FreqCalProgress.Value = Math.Min(_freqCalProgressSteps, 100);
    }

    private void OnCalAbortStateReported(int value)
    {
        if (!Dispatcher.CheckAccess())
        {
            Dispatcher.BeginInvoke(() => OnCalAbortStateReported(value));
            return;
        }

        if (value == 1)
        {
            EndFreqCalAbortDrain("server");
            return;
        }

        if (value == 2)
        {
            ViewModel?.MonitorTextBoxText(" Freq Cal: start refused by server (drain pending)");
            if (_freqCalInProgress)
            {
                _freqCalAbortDrainPending = true;
                ResetFreqCalSessionOnStop();
                BeginFreqCalAbortDrain();
            }
        }
    }

    private void OnCalStatusReported(int value)
    {
        if (!Dispatcher.CheckAccess())
        {
            Dispatcher.BeginInvoke(() => OnCalStatusReported(value));
            return;
        }

        bool wasInProgress = _freqCalInProgress;
        bool wasAuto = _freqCalIsAuto;
        SetFreqCalRunActive(false);
        _freqCalIsAuto = false;

        if (wasInProgress && _freqCalAskToStore)
        {
            _freqCalAskToStore = false;
            if (FreqCalProgress != null)
                FreqCalProgress.Value = value == 1 ? 100 : 0;
            ViewModel?.MonitorTextBoxText($" Freq Cal: AUTO measured, status {value}");
            ClearFreqCalRunningHint();
            AskToStoreFreqCal(value);
            return;
        }

        SetFreqCalControlsEnabled(true);

        if (wasInProgress)
        {
            bool ok = value == 1 && (_freqCal.Reason ?? 0) == 0;
            string statusText;
            if (wasAuto)
                statusText = ok ? "AUTO COMPLETED" : "AUTO FAILED";
            else
                statusText = ok ? "CHECK COMPLETED" : "CHECK FAILED";

            if (ok && FreqCalProgress != null)
                FreqCalProgress.Value = 100;

            if (value == 2)
                statusText += "\r\n" + FreqCalNotStoredText;
            else if (ok && _freqCalHaveDelta && Math.Abs(_lastCalDelta) < 10000)
                statusText += FreqCal.Gap + _freqCal.Detail(wasAuto, _lastCalDelta, _freqCalRadioPpm);
            else if (!ok && _freqCal.FromNewServer)
                statusText += "\r\n" + _freqCal.FailText();
            else if (!ok && !wasAuto)
                statusText += "\r\nError may be more than 50 Hz. Run AUTO.";
            if (wasAuto && ok)
                _freqCalResetPendingAuto = false;
            _lastCalDelta = 0;
            _freqCalHaveDelta = false;

            if (FreqCalStatusLabel != null)
            {
                FreqCalStatusLabel.Text = statusText;
                FreqCalStatusLabel.Foreground = ok ? FreqCalOkBrush : FreqCalFailBrush;
            }
            ViewModel?.MonitorTextBoxText(
                $" Freq Cal: {(wasAuto ? "AUTO" : "CHECK")} status received: {value} (1=COMPLETED)");
            ClearFreqCalRunningHint();
            CompleteFreqCalRestoreIfPending();
        }
        else
        {
            ViewModel?.MonitorTextBoxText($" Freq Cal: status received: {value}");
            if (value == 2 && FreqCalStatusLabel != null)      // MANUAL accept or RESET
            {
                FreqCalStatusLabel.Text = "NOT STORED\r\n" + FreqCalNotStoredText;
                FreqCalStatusLabel.Foreground = FreqCalFailBrush;
            }
        }
    }

    private const string FreqCalNotStoredText = "The radio did not take the new value. Try again.";

    private static string FreqCalPpmText(int hundredths) => FreqCal.Ppm(hundredths);

    /// <summary>The correction in use, from the server: when MANUAL starts, after a MANUAL step and after each result.</summary>
    private void OnCalPpmReported(int value)
    {
        if (!Dispatcher.CheckAccess())
        {
            Dispatcher.BeginInvoke(() => OnCalPpmReported(value));
            return;
        }
        _freqCalRadioPpm = value;
        ViewModel?.MonitorTextBoxText($" Freq Cal: correction in use {FreqCalPpmText(value)} ppm");
        if (FreqCalStatusLabel == null) return;
        if (_freqCalManualMode)
        {
            _freqCalFineSteps = true;
            FreqCalStatusLabel.Text = $"MANUAL CALIBRATION\r\nCorrection {FreqCalPpmText(value)} ppm";
        }
        else if (FreqCalStatusLabel.Text is "MANUAL CALIBRATED" or "NOT CALIBRATED" or "RESET")
            FreqCalStatusLabel.Text += $"\r\nCorrection {FreqCalPpmText(value)} ppm";
    }

    private void OnCalDeltaReported(int value)
    {
        _lastCalDelta = value;
        _freqCalHaveDelta = true;

        if (!Dispatcher.CheckAccess())
        {
            Dispatcher.BeginInvoke(() => OnCalDeltaReported(value));
            return;
        }

        // Status can arrive before the delta. Match the title line and fill the detail.
        if (FreqCalStatusLabel != null &&
            Math.Abs(value) < 10000 &&
            !FreqCalStatusLabel.Text.Contains("Hz") &&
            (FreqCalStatusLabel.Text == "AUTO COMPLETED" || FreqCalStatusLabel.Text == "CHECK COMPLETED"))
        {
            bool auto = FreqCalStatusLabel.Text == "AUTO COMPLETED";
            FreqCalStatusLabel.Text += FreqCal.Gap + _freqCal.Detail(auto, value, _freqCalRadioPpm);
            _lastCalDelta = 0;
            _freqCalHaveDelta = false;
        }

        ViewModel?.MonitorTextBoxText($" Freq Cal: Delta received: {value} Hz");
    }
}
