using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using MSCC.Wpf.ViewModels;

namespace MSCC.Wpf;

public partial class RemoteAfWindow : Window
{
    private static double? s_left, s_top, s_width, s_height;
    private MainViewModel? _vm;
    private bool _ready;
    private readonly System.Windows.Threading.DispatcherTimer _radeTimer = new() { Interval = TimeSpan.FromMilliseconds(500) };

    public RemoteAfWindow()
    {
        InitializeComponent();
        SourceInitialized += OnSourceInitialized;
        Loaded += OnLoaded;
        Closed += OnClosed;
    }

    private void OnSourceInitialized(object? sender, EventArgs e)
    {
        // Sticky across restarts (Ron 2026-11-30): first open of a session takes the saved
        // REMOTE_LEFT / TOP / WIDTH / HEIGHT, if that spot is still on a screen.
        if (s_left == null)
        {
            double l = SpectrumWaterfallSettings.RemoteLeft, t = SpectrumWaterfallSettings.RemoteTop;
            if (!double.IsNaN(l) && !double.IsNaN(t) &&
                l > SystemParameters.VirtualScreenLeft - 50 && l < SystemParameters.VirtualScreenLeft + SystemParameters.VirtualScreenWidth - 50 &&
                t > SystemParameters.VirtualScreenTop - 20 && t < SystemParameters.VirtualScreenTop + SystemParameters.VirtualScreenHeight - 50)
            {
                s_left = l;
                s_top = t;
                if (!double.IsNaN(SpectrumWaterfallSettings.RemoteWidth)) s_width = SpectrumWaterfallSettings.RemoteWidth;
                if (!double.IsNaN(SpectrumWaterfallSettings.RemoteHeight)) s_height = SpectrumWaterfallSettings.RemoteHeight;
            }
        }
        if (s_left is double left && s_top is double top)
        {
            WindowStartupLocation = WindowStartupLocation.Manual;
            Left = left;
            Top = top;
            if (s_width is double w && w >= MinWidth)
                Width = w;
            // Height follows the content (SizeToContent) since the log box went (2026-12-10).
        }
        CopyChromeFromOwner();
    }

    private void CopyChromeFromOwner()
    {
        if ((Owner ?? Application.Current?.MainWindow) is MainWindow mw)
            ApplyChrome(mw.Resources, !Skins.SkinManager.IsOff);
    }

    /// <summary>Colors of the main window (pickers or skin), also while this window is open (Ron 2027-01-01).
    /// BACKGROUND = window, PANEL = the two cards, ACCENT = headings and numbers. Lit bars stay green with the
    /// pickers (Ron: BUTTON may be red, and red is PTT); a skin has its own lit color.</summary>
    private void ApplyChrome(ResourceDictionary main, bool skinOn)
    {
        foreach (string key in new[] { "UiWindowBackgroundBrush", "UiPanelBackgroundBrush", "UiPrimaryTextBrush", "UiMutedTextBrush" })
            if (main[key] is SolidColorBrush b)
                Resources[key] = b;
        if (main["UiAccentBrush"] is SolidColorBrush accent)
            Resources["UiAccentTextBrush"] = accent;
        if (Resources["UiWindowBackgroundBrush"] is SolidColorBrush win)
        {
            Background = win;
            // The main window's text colors suit PANEL; the text outside the cards is on BACKGROUND.
            double lum = 0.299 * win.Color.R + 0.587 * win.Color.G + 0.114 * win.Color.B;
            Resources["UiOutsideTextBrush"] = skinOn ? Resources["UiMutedTextBrush"] : lum > 140 ? OutsideDark : OutsideLight;
        }
        // A skin has one color for window and panel: there the cards keep their light tint.
        Resources["UiCardFillBrush"] = skinOn ? CardTint : Resources["UiPanelBackgroundBrush"];
        Resources["UiLitBrush"] = skinOn && main["UiButtonSelectedBrush"] is SolidColorBrush lit ? lit : LitGreen;
    }

    private static readonly Brush OutsideDark = Frozen(0x44, 0x44, 0x44), OutsideLight = Frozen(0xD0, 0xD0, 0xD0);
    private static readonly Brush CardTint = new SolidColorBrush(Color.FromArgb(0x12, 0xFF, 0xFF, 0xFF));
    private static readonly Brush LitGreen = Frozen(0x00, 0xE0, 0x8A);

    private void OnLoaded(object sender, RoutedEventArgs e)
    {
        try
        {
            _vm = DataContext as MainViewModel;
            if (_vm == null)
            {
                MSCC.Core.Logging.DebugMonitor.MonitorTextBoxText(" Remote AF window: no ViewModel");
                return;
            }

            PlayDeviceCombo.Items.Clear();
            foreach (var d in RemoteAudio.RemoteAfEngine.PlayDevices)
                PlayDeviceCombo.Items.Add(new ComboBoxItem { Content = d.Name, Tag = d.Index });
            MicDeviceCombo.Items.Clear();
            foreach (var d in RemoteAudio.RemoteAfEngine.MicDevices)
                MicDeviceCombo.Items.Add(new ComboBoxItem { Content = d.Name, Tag = d.Index });

            PlayVolumeSlider.Value = SpectrumWaterfallSettings.RemotePlayVolume;
            MicVolumeSlider.Value = SpectrumWaterfallSettings.RemoteMicVolume;
            MuteCheck.IsChecked = SpectrumWaterfallSettings.RemotePlayMute;
            EqEnableCheck.IsChecked = SpectrumWaterfallSettings.RemoteEqEnabled;
            EqLowSlider.Value = SpectrumWaterfallSettings.RemoteEqLowDb;
            EqMidSlider.Value = SpectrumWaterfallSettings.RemoteEqMidDb;
            EqHighSlider.Value = SpectrumWaterfallSettings.RemoteEqHighDb;

            _vm.RemoteAfLog += OnEngineLog;
            RefreshPath();
            LoadSetups();
            _ready = true;
            ApplyEq();
            StatusText.Text = _vm.RemoteAf?.Status ?? "—";
            _radeTimer.Tick += (_, _) => UpdateRadeStatus();
            _micBarTimer.Tick += (_, _) => UpdateMicBar();
            _micBarTimer.Start();
            FreeDvReporterWindow.OpenChanged += UpdateReporterButton;
            MainWindow.ChromeApplied += CopyChromeFromOwner;
            UpdateReporterButton();
            _radeTimer.Start();
        }
        catch (Exception ex)
        {
            _ready = true;
            MSCC.Core.Logging.DebugMonitor.MonitorTextBoxText(" Remote AF window load error: " + ex.Message);
        }
    }

    // ---- MIC level bar (Ron 2026-12-08: bar on the MIC line, with some hysteresis) ----
    private const double BarFloorDb = -40, BarDecayDbPerTick = 1.2, BarHoldDecayDbPerTick = 0.6;
    // FreeDV convention (Ron 2026-12-10): mic peaks about 0.4 of full scale = -8 dB.
    private const double BarGreenDb = -8, BarAmberDb = -3;
    private static readonly System.Windows.Media.Brush BarGreen = Frozen(0x2E, 0x9D, 0x3E);
    private static readonly System.Windows.Media.Brush BarAmber = Frozen(0xE0, 0xA8, 0x20);
    private static readonly System.Windows.Media.Brush BarRed = Frozen(0xE0, 0x30, 0x20);
    private readonly System.Windows.Threading.DispatcherTimer _micBarTimer = new() { Interval = TimeSpan.FromMilliseconds(50) };
    private double _barDb = BarFloorDb, _holdDb = BarFloorDb;
    private DateTime _holdUntil;
    private DateTime _barRedUntil;

    private static System.Windows.Media.Brush Frozen(byte r, byte g, byte b)
    {
        var br = new System.Windows.Media.SolidColorBrush(System.Windows.Media.Color.FromRgb(r, g, b));
        br.Freeze();
        return br;
    }

    private double BarX(double db) =>
        Math.Clamp((db - BarFloorDb) / -BarFloorDb, 0, 1) * MicBarTrack.ActualWidth;

    /// <summary>50 ms: fast attack, slow fall (~24 dB/s); peak marker held 1 s then falls; clip = red 1 s.</summary>
    private void UpdateMicBar()
    {
        if (_vm != null && (_vm.PttLit != _shownTx || _vm.RadeEndOfOverActive != _shownEoo))
            ShowRadeState(_vm.RemoteAf?.RadeStatus ?? "");   // PTT shows at once, not at the next 0.5 s
        if (_vm?.RemoteAf == null || RadeMicRow.Visibility != Visibility.Visible) return;
        int peak = _vm.RemoteAf.PollRadeBarPeak(out bool tx);
        double db = peak > 0 ? 20 * Math.Log10(peak / 32768.0) : BarFloorDb;
        if (!tx) db = BarFloorDb;
        var now = DateTime.UtcNow;
        if (peak >= 32700) _barRedUntil = now.AddSeconds(1);

        _barDb = db >= _barDb ? db : Math.Max(db, _barDb - BarDecayDbPerTick);
        if (db >= _holdDb) { _holdDb = db; _holdUntil = now.AddSeconds(1); }
        else if (now > _holdUntil) _holdDb = Math.Max(_barDb, _holdDb - BarHoldDecayDbPerTick);

        MicBarFill.Width = BarX(_barDb);
        MicBarFill.Fill = now < _barRedUntil || _barDb > BarAmberDb ? BarRed : _barDb > BarGreenDb ? BarAmber : BarGreen;
        MicBarTarget.Margin = new Thickness(BarX(BarGreenDb), 0, 0, 0);
        bool showHold = _holdDb > BarFloorDb + 1;
        MicBarHold.Visibility = showHold ? Visibility.Visible : Visibility.Collapsed;
        if (showHold) MicBarHold.Margin = new Thickness(Math.Max(0, BarX(_holdDb) - 2), 0, 0, 0);
    }

    private string _micClipText = "";
    private DateTime _micClipUntil = DateTime.MinValue;

    private void UpdateRadeStatus()
    {
        UpdateRadeRecord();
        string s = _vm?.RemoteAf?.RadeStatus ?? "";
        ShowRadeState(s);
        string sync = _vm?.RemoteAf?.RadeSyncLine ?? "";
        RadeSyncText.Text = sync;
        RadeSyncText.Visibility = sync.Length > 0 ? Visibility.Visible : Visibility.Collapsed;
        if (sync.Length > 0)
        {
            string last = SpectrumWaterfallSettings.RemoteRadeLastHeard ?? "";
            RadeLastHeardText.Text = "Last heard: " + (last.Length > 0 ? last : "-");
            RadeLastHeardText.Visibility = Visibility.Visible;
        }
        else RadeLastHeardText.Visibility = Visibility.Collapsed;
        bool clipped = false;
        string mic = _vm?.RemoteAf?.PollRadeMicLine(out clipped) ?? "";
        // Hold a clip on screen for 1 s so a single loud word can be seen; drops at once on unkey.
        if (clipped) { _micClipText = mic; _micClipUntil = DateTime.UtcNow.AddSeconds(1); }
        else if (mic != "MIC: -" && mic.Length > 0 && DateTime.UtcNow < _micClipUntil) { mic = _micClipText; clipped = true; }
        else _micClipUntil = DateTime.MinValue;
        RadeMicText.Text = mic;
        RadeMicRow.Visibility = mic.Length > 0 ? Visibility.Visible : Visibility.Collapsed;
        if (clipped)
            RadeMicText.Foreground = System.Windows.Media.Brushes.OrangeRed;
        else
            RadeMicText.Foreground = PanelText;
    }

    // ---- RADE status panel (Ron 2027-01-01): lamp + SYNC / NO SYNC / TRANSMIT in large letters, SNR or
    // the tuning hint at the right. s is RadeSession.Status(): "RADE V2: SYNC  SNR 14 dB  +2 Hz",
    // "RADE V2: no sync", "RADE V2: no sync - signal too high, move the dial UP".
    private static readonly Brush PanelText = Frozen(0xF0, 0xF0, 0xF0), PanelDim = Frozen(0xB8, 0xC0, 0xCC);
    private static readonly Brush TxRed = Frozen(0xE5, 0x39, 0x35), EooOrange = Frozen(0xFB, 0x8C, 0x00);
    private bool _shownTx, _shownEoo;

    private void ShowRadeState(string s)
    {
        _shownTx = _vm?.PttLit == true;
        _shownEoo = _vm?.RadeEndOfOverActive == true;
        RadePanel.Visibility = s.Length > 0 ? Visibility.Visible : Visibility.Collapsed;
        string rest = s.Substring(s.IndexOf(':') + 1).Trim();
        bool sync = rest.StartsWith("SYNC", StringComparison.Ordinal);
        int hint = rest.IndexOf(" - ", StringComparison.Ordinal);
        Brush color = _shownEoo ? EooOrange : _shownTx ? TxRed : sync ? LitGreen : PanelDim;
        RadeLamp.Fill = color;
        RadeStateText.Foreground = color;
        RadeStateText.Text = _shownEoo ? "END OF OVER" : _shownTx ? "TRANSMIT" : sync ? "SYNC" : rest == "—" ? "—" : "NO SYNC";
        RadeStatusText.Text = _shownTx || _shownEoo ? "" : sync ? rest.Substring(4).Trim() : hint >= 0 ? rest.Substring(hint + 3) : "";
        RadeStatusText.Foreground = sync ? PanelText : BarAmber;
    }

    /// <summary>Recording message below Mute phones / Record / Playback EQ (Ron 2026-12-31).</summary>
    private void UpdateRadeRecord()
    {
        bool failed = false;
        string text = _vm?.RemoteAf?.RadeRecordStatus(out failed) ?? "";
        RadeRecordText.Text = text;
        // In RADE its line stays, also when empty: the window must not change size with every message.
        RadeRecordText.Visibility = text.Length > 0 ? Visibility.Visible
            : RadeRecordCheck.Visibility == Visibility.Visible ? Visibility.Hidden : Visibility.Collapsed;
        if (failed)
            RadeRecordText.Foreground = BarAmber;
        else
            RadeRecordText.SetResourceReference(System.Windows.Controls.TextBlock.ForegroundProperty, "UiAccentTextBrush");
    }

    private void RadeRecord_Changed(object sender, RoutedEventArgs e)
    {
        if (!_ready || _vm == null) return;
        bool on = RadeRecordCheck.IsChecked == true;
        RemoteAudio.RadeRxRecorder.Enabled = on;
        if (SpectrumWaterfallSettings.RemoteRadeRecord != on)
        {
            SpectrumWaterfallSettings.RemoteRadeRecord = on;
            SaveSettings();
            AppendLog("RADE receive recording " + (on ? "on" : "off"));
        }
        UpdateRadeRecord();
    }

    /// <summary>Record beside AGC (Ron 2026-12-31): the overs you send.</summary>
    private void TxRecord_Changed(object sender, RoutedEventArgs e)
    {
        if (!_ready || _vm == null) return;
        bool on = TxRecordCheck.IsChecked == true;
        RemoteAudio.RadeTxStream.RecordEnabled = on;
        if (SpectrumWaterfallSettings.RemoteRadeTxRecord == on) return;
        SpectrumWaterfallSettings.RemoteRadeTxRecord = on;
        SaveSettings();
        AppendLog("RADE transmit recording " + (on ? "on" : "off"));
    }

    private void RxFolder_Click(object sender, RoutedEventArgs e) =>
        OpenRecordings(RemoteAudio.RadeRxRecorder.Folder);

    private void TxFolder_Click(object sender, RoutedEventArgs e) =>
        OpenRecordings(RemoteAudio.RadeTxStream.RecordFolder);

    private void OpenRecordings(string dir)
    {
        try
        {
            System.IO.Directory.CreateDirectory(dir);
            System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo("explorer.exe", "\"" + dir + "\"") { UseShellExecute = true });
        }
        catch (Exception ex) { AppendLog("Can't open the RADE recordings folder: " + ex.Message); }
    }

    private void RadeSync_Click(object sender, System.Windows.Input.MouseButtonEventArgs e)
    {
        _vm?.RemoteAf?.ResetRadeSync();
        AppendLog("RADE sync counters reset");
    }

    private void Reporter_Click(object sender, RoutedEventArgs e)
    {
        if (_vm == null) return;
        FreeDvReporterWindow.Toggle(Application.Current?.MainWindow ?? this, _vm);
    }

    /// <summary>REPORTER lit while the reporter window is open.</summary>
    private void UpdateReporterButton()
    {
        if (FreeDvReporterWindow.IsOpen)
            ReporterButton.SetResourceReference(BackgroundProperty, "UiLitBrush");
        else
            ReporterButton.ClearValue(BackgroundProperty);
    }

    private void Rade_Changed(object sender, RoutedEventArgs e)
    {
        if (!_ready || _vm == null) return;
        bool on = RadeCheck.IsChecked == true;
        // Tick: the last RADE setup used. Untick: the last Digital setup used (devices, volumes, mute).
        if (on != _vm.RemoteRadeAudio && TryApplyLastSetup(digital: true, rade: on))
        {
            UpdateRadeStatus();
            return;
        }
        if (_vm.RemoteRadeAudio != on)
            _vm.RemoteRadeAudio = on;
        UpdateRadeStatus();
    }

    /// <summary>
    /// Apply the last setup used of one kind (Phones, Digital, or Digital + RADE), if it still exists.
    /// Returns false when there is none (the caller then just switches as before).
    /// </summary>
    private void RadeVersion_Changed(object sender, SelectionChangedEventArgs e)
    {
        if (!_ready || _vm == null) return;
        bool v1 = (RadeVersionCombo.SelectedItem as ComboBoxItem)?.Tag as string == "1";
        if (_vm.RemoteRadeV1 != v1)
            _vm.RemoteRadeV1 = v1;   // reopens RADE if it runs, refreshes the window
        UpdateRadeStatus();
    }

    private bool TryApplyLastSetup(bool digital, bool rade = false)
    {
        string last = !digital ? SpectrumWaterfallSettings.RemoteLastPhonesSetup
                    : rade ? SpectrumWaterfallSettings.RemoteLastRadeSetup
                    : SpectrumWaterfallSettings.RemoteLastDigitalSetup;
        if (string.IsNullOrWhiteSpace(last)) return false;
        var s = _setups.Find(x => x.Digital == digital && x.Rade == (digital && rade) &&
            string.Equals(x.Name, last, StringComparison.OrdinalIgnoreCase));
        if (s == null) return false;
        FillSetupCombo(s.Name);
        ApplySetup(s);
        return true;
    }

    /// <summary>Remember the last Phones, Digital and RADE setup used.</summary>
    private static void NoteSetupUsed(RemoteAudio.RemoteAudioSetup s)
    {
        if (!s.Digital)
            SpectrumWaterfallSettings.RemoteLastPhonesSetup = s.Name;
        else if (s.Rade)
            SpectrumWaterfallSettings.RemoteLastRadeSetup = s.Name;
        else
            SpectrumWaterfallSettings.RemoteLastDigitalSetup = s.Name;
        try { SpectrumWaterfallSettings.Save(); } catch { /* best-effort */ }
    }

    private void OnClosed(object? sender, EventArgs e)
    {
        _radeTimer.Stop();
        _micBarTimer.Stop();
        FreeDvReporterWindow.OpenChanged -= UpdateReporterButton;
        MainWindow.ChromeApplied -= CopyChromeFromOwner;
        if (WindowState == WindowState.Normal)
        {
            s_left = Left;
            s_top = Top;
            s_width = Width;
            s_height = Height;
            SpectrumWaterfallSettings.RemoteLeft = Left;
            SpectrumWaterfallSettings.RemoteTop = Top;
            SpectrumWaterfallSettings.RemoteWidth = Width;
            SpectrumWaterfallSettings.RemoteHeight = Height;
            try { SpectrumWaterfallSettings.Save(); } catch { /* ignore */ }
        }
        if (_vm != null)
            _vm.RemoteAfLog -= OnEngineLog;
        _vm = null;
    }

    /// <summary>R-Phones vs R-Digital chrome: VAC devices, hide EQ.</summary>
    public void RefreshPath()
    {
        if (_vm == null) return;
        bool digi = _vm.RemoteDigitalAudio;
        bool rade = digi && _vm.RemoteRadeAudio;
        string rn = _vm.RadeVersionName;
        bool local = _vm.LocalRadeOnly;   // 12.11.0: servers on this PC = RADE only
        Title = local ? rn : rade ? "Remote Digital - " + rn : digi ? "Remote Digital" : "Remote Phones";
        // RADE how-to text removed (Ron 2026-12-08): the manual covers it.
        VacHint.Text = rade
            ? ""
            : digi
            ? "WSJT-X: TS-2000, CAT on the COM in Settings, PTT as on the CAT line below, audio CABLE Output / CABLE Input, Tx ~1500 Hz. Play=CABLE Input, Mic=CABLE Output."
            : "";
        RadeCheck.Visibility = digi && !local ? Visibility.Visible : Visibility.Collapsed;
        PathPhones.Visibility = local ? Visibility.Collapsed : Visibility.Visible;
        PathDigital.Visibility = local ? Visibility.Collapsed : Visibility.Visible;
        MonitorCheck.Visibility = local ? Visibility.Collapsed : Visibility.Visible;
        RadeVersionCombo.Visibility = digi ? Visibility.Visible : Visibility.Collapsed;
        VacHint.Visibility = digi && !rade ? Visibility.Visible : Visibility.Collapsed;
        RadeRecordCheck.Visibility = rade ? Visibility.Visible : Visibility.Collapsed;
        RxFolderButton.Visibility = RadeRecordCheck.Visibility;
        UpdateRadeRecord();
        string catPort = _vm.RemoteCat?.PortName ?? CommPortConfig.Load().PortName;
        bool catOpen = _vm.RemoteCat?.IsOpen == true;
        CatHint.Text = local
            ? "Servers on this PC: CAT stays on the servers' COM port. Tune and PTT in MSCC."
            : !digi
            ? "CAT idle — tune and PTT in MSCC."
            : catOpen
                ? $"CAT: TS-2000 on {catPort} (WSJT-X serial). Freq/mode/PTT → radio via 8888. " +
                  (_vm.RemoteCat!.PttPin switch
                  {
                      1 => "PTT: CAT or RTS.",
                      2 => "PTT: CAT or DTR.",
                      _ => "PTT: CAT (PTT line off in Settings).",
                  })
                : $"CAT: not open ({catPort}). Check Settings COM.";
        // EQ: Phones and RADE (own set, Ron 2026-12-08); hidden and off for plain Digital.
        EqPanel.Visibility = digi && !rade ? Visibility.Collapsed : Visibility.Visible;
        EqEnableCheck.Visibility = EqPanel.Visibility;
        TxEqPanel.Visibility = rade ? Visibility.Visible : Visibility.Collapsed;   // RADE mic TX EQ (12-15)
        ResetTxEqButton.Visibility = TxEqPanel.Visibility;
        ResetRxEqButton.Visibility = EqPanel.Visibility;
        PttButton.Visibility = TxEqPanel.Visibility;   // RADE only (Ron 2027-01-01)
        MicVolumeSlider.IsEnabled = true;
        int micPct = SpectrumWaterfallSettings.RemoteMicVolumePercent(digi, rade);
        MicVolumeSlider.Value = micPct;
        if (MicVolumeLabel != null)
            MicVolumeLabel.Text = micPct.ToString();
        if (_vm.RemoteAf != null)
            _vm.RemoteAf.MicVolume = micPct / 100f;

        bool wasReady = _ready;
        _ready = false;
        PathPhones.IsChecked = !digi;
        PathDigital.IsChecked = digi;
        RadeCheck.IsChecked = _vm.RemoteRadeAudio;
        RadeVersionCombo.SelectedIndex = _vm.RemoteRadeV1 ? 0 : 1;
        // Saved name for this path first (Phones and Digital each keep their own).
        SelectByTag(PlayDeviceCombo, _vm.ResolveRemotePlayDevice());
        SelectByTag(MicDeviceCombo, _vm.ResolveRemoteMicDevice());
        if (rade)
        {
            EqEnableCheck.IsChecked = SpectrumWaterfallSettings.RemoteRadeEqEnabled;
            EqLowSlider.Value = SpectrumWaterfallSettings.RemoteRadeEqLowDb;
            EqMidSlider.Value = SpectrumWaterfallSettings.RemoteRadeEqMidDb;
            EqHighSlider.Value = SpectrumWaterfallSettings.RemoteRadeEqHighDb;
        }
        else if (!digi)
        {
            EqEnableCheck.IsChecked = SpectrumWaterfallSettings.RemoteEqEnabled;
            EqLowSlider.Value = SpectrumWaterfallSettings.RemoteEqLowDb;
            EqMidSlider.Value = SpectrumWaterfallSettings.RemoteEqMidDb;
            EqHighSlider.Value = SpectrumWaterfallSettings.RemoteEqHighDb;
        }
        TxEqEnableCheck.IsChecked = SpectrumWaterfallSettings.RemoteRadeTxEqEnabled;
        TxAgcCheck.IsChecked = SpectrumWaterfallSettings.RemoteRadeAgcEnabled;
        RadeRecordCheck.IsChecked = SpectrumWaterfallSettings.RemoteRadeRecord;
        TxRecordCheck.IsChecked = SpectrumWaterfallSettings.RemoteRadeTxRecord;
        TxEqLowSlider.Value = SpectrumWaterfallSettings.RemoteRadeTxEqLowDb;
        TxEqMidSlider.Value = SpectrumWaterfallSettings.RemoteRadeTxEqMidDb;
        TxEqHighSlider.Value = SpectrumWaterfallSettings.RemoteRadeTxEqHighDb;
        _ready = wasReady;
        if (_ready && !_applyingSetup)
            ShowFittingSetup();   // before ApplyEq: the EQ goes into the setup in use
        ApplyEq();
    }

    private static void SelectByTag(ComboBox box, int tag)
    {
        for (int i = 0; i < box.Items.Count; i++)
        {
            if (box.Items[i] is ComboBoxItem it && it.Tag is int t && t == tag)
            {
                box.SelectedIndex = i;
                return;
            }
        }
        if (box.Items.Count > 0)
            box.SelectedIndex = 0;
    }

    /// <summary>Window messages go to the main LOG (the window's own log box was removed 2026-12-10).</summary>
    private void AppendLog(string line) =>
        MSCC.Core.Logging.DebugMonitor.MonitorTextBoxText(" Remote AF: " + line);

    /// <summary>Remote audio engine said something (already in the main LOG): refresh the status line.</summary>
    private void OnEngineLog(string line)
    {
        Dispatcher.BeginInvoke(() =>
        {
            if (_vm?.RemoteAf != null)
                StatusText.Text = _vm.RemoteAf.Status;
        });
    }

    private void Path_Changed(object sender, RoutedEventArgs e)
    {
        if (!_ready || _vm == null) return;
        bool digi = PathDigital.IsChecked == true;
        if (_vm.RemoteDigitalAudio == digi) return;
        // Phones / Digital click: back to the last setup used on that path (Ron 2026-12-06).
        // Back to Digital keeps RADE as it was (Ron 2026-12-09: the plain Digital setup unticked it).
        if (TryApplyLastSetup(digi, rade: digi && _vm.RemoteRadeAudio))
            return;
        _vm.RemoteDigitalAudio = digi;
    }

    private void PlayDevice_Changed(object sender, SelectionChangedEventArgs e)
    {
        if (!_ready || _vm == null) return;
        if (PlayDeviceCombo.SelectedItem is ComboBoxItem it && it.Tag is int idx)
        {
            _vm.SaveRemoteDeviceChoice(play: true, idx);
            _vm.RestartRemoteAfRx();
        }
    }

    private void MicDevice_Changed(object sender, SelectionChangedEventArgs e)
    {
        if (!_ready || _vm == null) return;
        if (MicDeviceCombo.SelectedItem is ComboBoxItem it && it.Tag is int idx)
        {
            _vm.SaveRemoteDeviceChoice(play: false, idx);
            _vm.RestartRemoteAfMic();
        }
    }

    private void PlayVolume_Changed(object sender, RoutedPropertyChangedEventArgs<double> e)
    {
        // ValueChanged also fires during InitializeComponent, before labels exist.
        if (PlayVolumeLabel != null)
            PlayVolumeLabel.Text = ((int)PlayVolumeSlider.Value).ToString();
        if (!_ready || _vm?.RemoteAf == null) return;
        int v = (int)PlayVolumeSlider.Value;
        _vm.RemoteAf.PlayVolume = v / 100f;
        SpectrumWaterfallSettings.RemotePlayVolume = v;
        SaveSettings();
        KeepVolumesInCurrentSetup();
    }

    private void MicVolume_Changed(object sender, RoutedPropertyChangedEventArgs<double> e)
    {
        if (MicVolumeLabel != null)
            MicVolumeLabel.Text = ((int)MicVolumeSlider.Value).ToString();
        if (!_ready || _vm?.RemoteAf == null) return;
        int v = (int)MicVolumeSlider.Value;
        _vm.RemoteAf.MicVolume = v / 100f;
        if (_vm.RemoteRadePath)
            SpectrumWaterfallSettings.RemoteRadeMicVolume = v;
        else if (_vm.RemoteDigitalAudio)
            SpectrumWaterfallSettings.RemoteDigitalMicVolume = v;
        else
            SpectrumWaterfallSettings.RemoteMicVolume = v;
        SaveSettings();
        KeepVolumesInCurrentSetup();
    }

    /// <summary>Ron 2026-12-14: volume in RADE was not sticky — the setup in use still held its old
    /// Play / Mic volume and put it back on every switch. Like the EQ, the setup in use (same path)
    /// now follows the volume sliders.</summary>
    private void KeepVolumesInCurrentSetup()
    {
        if (_applyingSetup || _vm == null || string.IsNullOrWhiteSpace(_lastSetup)) return;
        var s = _setups.Find(x => string.Equals(x.Name, _lastSetup, StringComparison.OrdinalIgnoreCase));
        if (s == null) return;
        bool digi = _vm.RemoteDigitalAudio;
        bool rade = digi && _vm.RemoteRadeAudio;
        if (s.Digital != digi || (s.Digital && s.Rade) != rade) return;   /* other path: leave it */
        int play = (int)PlayVolumeSlider.Value;
        int mic = (int)MicVolumeSlider.Value;
        if (s.PlayVolume == play && s.MicVolume == mic) return;
        s.PlayVolume = play;
        s.MicVolume = mic;
        PersistSetups();
    }

    private void Mute_Changed(object sender, RoutedEventArgs e)
    {
        if (!_ready || _vm?.RemoteAf == null) return;
        bool mute = MuteCheck.IsChecked == true;
        _vm.RemoteAf.PlayMuted = mute;
        SpectrumWaterfallSettings.RemotePlayMute = mute;
        SaveSettings();
    }

    private void Eq_Changed(object sender, RoutedEventArgs e) => ApplyEq();

    private void EqSlider_Changed(object sender, RoutedPropertyChangedEventArgs<double> e) => ApplyEq();

    private void ResetEq_Click(object sender, RoutedEventArgs e)
    {
        EqEnableCheck.IsChecked = false;
        EqLowSlider.Value = 0;
        EqMidSlider.Value = 0;
        EqHighSlider.Value = 0;
        ApplyEq();
    }

    private void ApplyEq()
    {
        // dB numbers right of the sliders, like the Mic EQ (Ron 2026-12-15)
        if (EqLowLabel != null) EqLowLabel.Text = DbText(EqLowSlider.Value);
        if (EqMidLabel != null) EqMidLabel.Text = DbText(EqMidSlider.Value);
        if (EqHighLabel != null) EqHighLabel.Text = DbText(EqHighSlider.Value);
        if (!_ready || _vm?.RemoteAf == null) return;
        bool digi = _vm.RemoteDigitalAudio;
        bool rade = digi && _vm.RemoteRadeAudio;
        if (digi && !rade)
        {
            _vm.RemoteAf.ApplyEq(false, 0, 0, 0);   /* plain Digital (WSJT-X): never EQ'd */
            return;
        }
        bool on = EqEnableCheck.IsChecked == true;
        float lo = (float)EqLowSlider.Value;
        float mid = (float)EqMidSlider.Value;
        float hi = (float)EqHighSlider.Value;
        _vm.RemoteAf.ApplyEq(on, lo, mid, hi);
        if (rade)
        {
            SpectrumWaterfallSettings.RemoteRadeEqEnabled = on;
            SpectrumWaterfallSettings.RemoteRadeEqLowDb = lo;
            SpectrumWaterfallSettings.RemoteRadeEqMidDb = mid;
            SpectrumWaterfallSettings.RemoteRadeEqHighDb = hi;
        }
        else
        {
            SpectrumWaterfallSettings.RemoteEqEnabled = on;
            SpectrumWaterfallSettings.RemoteEqLowDb = lo;
            SpectrumWaterfallSettings.RemoteEqMidDb = mid;
            SpectrumWaterfallSettings.RemoteEqHighDb = hi;
        }
        SaveSettings();
        KeepEqInCurrentSetup(rade, on, lo, mid, hi);
    }

    /// <summary>Ron 2026-12-09: EQ was not sticky — the setup in use still held its old EQ and
    /// put it back on every switch. The setup in use (same path) now follows the EQ controls.</summary>
    private void KeepEqInCurrentSetup(bool rade, bool on, float lo, float mid, float hi)
    {
        if (_applyingSetup || string.IsNullOrWhiteSpace(_lastSetup)) return;
        var s = _setups.Find(x => string.Equals(x.Name, _lastSetup, StringComparison.OrdinalIgnoreCase));
        if (s == null || s.Digital != rade || (rade && !s.Rade)) return;   /* other path: leave it */
        if (s.EqOn == on && s.EqLow == lo && s.EqMid == mid && s.EqHigh == hi) return;
        s.EqOn = on;
        s.EqLow = lo;
        s.EqMid = mid;
        s.EqHigh = hi;
        PersistSetups();
    }

    // ---- RADE mic TX EQ (Ron 2026-12-15): below Mic vol, RADE only. Shapes the voice before the
    // RADE encoder (RadeTxStream.MicEq); saved as REMOTE_RADE_TX_EQ* and in RADE setups.

    private void TxEq_Changed(object sender, RoutedEventArgs e) => ApplyTxEq();

    private void TxEqSlider_Changed(object sender, RoutedPropertyChangedEventArgs<double> e) => ApplyTxEq();

    private void ResetTxEq_Click(object sender, RoutedEventArgs e)
    {
        TxEqEnableCheck.IsChecked = false;
        TxEqLowSlider.Value = 0;
        TxEqMidSlider.Value = 0;
        TxEqHighSlider.Value = 0;
        ApplyTxEq();
    }

    private void ApplyTxEq()
    {
        if (TxEqLowLabel != null) TxEqLowLabel.Text = DbText(TxEqLowSlider.Value);
        if (TxEqMidLabel != null) TxEqMidLabel.Text = DbText(TxEqMidSlider.Value);
        if (TxEqHighLabel != null) TxEqHighLabel.Text = DbText(TxEqHighSlider.Value);
        if (!_ready || _vm == null || TxEqEnableCheck == null) return;
        bool on = TxEqEnableCheck.IsChecked == true;
        float lo = (float)TxEqLowSlider.Value;
        float mid = (float)TxEqMidSlider.Value;
        float hi = (float)TxEqHighSlider.Value;
        RemoteAudio.RadeTxStream.ApplyMicEq(on, lo, mid, hi);
        if (SpectrumWaterfallSettings.RemoteRadeTxEqEnabled != on || SpectrumWaterfallSettings.RemoteRadeTxEqLowDb != lo ||
            SpectrumWaterfallSettings.RemoteRadeTxEqMidDb != mid || SpectrumWaterfallSettings.RemoteRadeTxEqHighDb != hi)
        {
            SpectrumWaterfallSettings.RemoteRadeTxEqEnabled = on;
            SpectrumWaterfallSettings.RemoteRadeTxEqLowDb = lo;
            SpectrumWaterfallSettings.RemoteRadeTxEqMidDb = mid;
            SpectrumWaterfallSettings.RemoteRadeTxEqHighDb = hi;
            SaveSettings();
        }
        KeepTxEqInCurrentSetup(on, lo, mid, hi);
    }

    /// <summary>RADE mic AGC (Ron 2026-12-23): checkbox beside Mic EQ, saved as REMOTE_RADE_AGC and in RADE setups.</summary>
    private void TxAgc_Changed(object sender, RoutedEventArgs e)
    {
        if (!_ready || _vm == null) return;
        bool on = TxAgcCheck.IsChecked == true;
        RemoteAudio.RadeMicAgc.Enabled = on;
        if (SpectrumWaterfallSettings.RemoteRadeAgcEnabled != on)
        {
            SpectrumWaterfallSettings.RemoteRadeAgcEnabled = on;
            SaveSettings();
            AppendLog("RADE mic AGC " + (on ? "on" : "off"));
        }
        if (_applyingSetup || string.IsNullOrWhiteSpace(_lastSetup)) return;
        var s = _setups.Find(x => string.Equals(x.Name, _lastSetup, StringComparison.OrdinalIgnoreCase));
        if (s == null || !(s.Digital && s.Rade) || (s.HasTxAgc && s.TxAgcOn == on)) return;
        s.HasTxAgc = true;
        s.TxAgcOn = on;
        if (!s.HasTxEq)   /* the AGC field comes after the Mic EQ fields in the file */
        {
            s.HasTxEq = true;
            s.TxEqOn = TxEqEnableCheck.IsChecked == true;
            s.TxEqLow = (float)TxEqLowSlider.Value;
            s.TxEqMid = (float)TxEqMidSlider.Value;
            s.TxEqHigh = (float)TxEqHighSlider.Value;
        }
        PersistSetups();
    }

    private static string DbText(double v) => v > 0.05 ? $"+{v:0}" : v.ToString("0");

    /// <summary>Like the receive EQ: the RADE setup in use follows the Mic EQ controls.</summary>
    private void KeepTxEqInCurrentSetup(bool on, float lo, float mid, float hi)
    {
        if (_applyingSetup || string.IsNullOrWhiteSpace(_lastSetup)) return;
        var s = _setups.Find(x => string.Equals(x.Name, _lastSetup, StringComparison.OrdinalIgnoreCase));
        if (s == null || !(s.Digital && s.Rade)) return;   /* only RADE setups carry it */
        if (s.HasTxEq && s.TxEqOn == on && s.TxEqLow == lo && s.TxEqMid == mid && s.TxEqHigh == hi) return;
        s.HasTxEq = true;
        s.TxEqOn = on;
        s.TxEqLow = lo;
        s.TxEqMid = mid;
        s.TxEqHigh = hi;
        PersistSetups();
    }

    // ---- Named setups (Ron's 2026-12-02 plan, built 2026-12-04) ----

    private List<RemoteAudio.RemoteAudioSetup> _setups = new();
    private string _lastSetup = "";
    private bool _fillingSetups;

    /// <summary>Fill the Setup list and show the last one used (its values are already the
    /// saved Remote settings, so nothing is applied here).</summary>
    private void LoadSetups()
    {
        try { _setups = RemoteAudio.RemoteAudioSetupStore.Load(out _lastSetup); }
        catch (Exception ex) { _setups = new(); AppendLog("Setups not loaded: " + ex.Message); }
        ShowFittingSetup();
    }

    /// <summary>Show the setup in use, but only if it is for the path running now (Ron 2026-12-27: the box
    /// said WSJT while RADE ran, and SAVE would have put the RADE settings in WSJT). Otherwise the last
    /// one used on this path, or no name.</summary>
    private void ShowFittingSetup()
    {
        if (_vm == null) return;
        bool digi = _vm.RemoteDigitalAudio;
        bool rade = digi && _vm.RemoteRadeAudio;
        string lastOfKind = !digi ? SpectrumWaterfallSettings.RemoteLastPhonesSetup
                          : rade ? SpectrumWaterfallSettings.RemoteLastRadeSetup
                          : SpectrumWaterfallSettings.RemoteLastDigitalSetup;
        var s = RemoteAudio.RemoteAudioSetup.Find(_setups, digi, rade, _vm.RemoteRadeV1, _lastSetup, lastOfKind);
        _lastSetup = s?.Name ?? "";
        FillSetupCombo(_lastSetup);
    }

    private void FillSetupCombo(string select)
    {
        _fillingSetups = true;
        try
        {
            SetupCombo.Items.Clear();
            bool radeOnly = _vm?.LocalRadeOnly == true;   // servers on this PC: RADE setups only
            foreach (var s in _setups)
                if (!radeOnly || (s.Digital && s.Rade))
                    SetupCombo.Items.Add(s);
            SetupCombo.SelectedItem = _setups.Find(s =>
                string.Equals(s.Name, select, StringComparison.OrdinalIgnoreCase));
        }
        finally { _fillingSetups = false; }
    }

    private void PersistSetups()
    {
        try { RemoteAudio.RemoteAudioSetupStore.Save(_setups, _lastSetup); }
        catch (Exception ex) { AppendLog("Setups not saved: " + ex.Message); }
    }

    private void Setup_Changed(object sender, SelectionChangedEventArgs e)
    {
        if (_fillingSetups || !_ready || _vm == null) return;
        if (SetupCombo.SelectedItem is not RemoteAudio.RemoteAudioSetup s) return;
        ApplySetup(s);
    }

    /// <summary>Picking a setup: path, devices, volumes, mute and EQ, and the audio restarts.</summary>
    private void ApplySetup(RemoteAudio.RemoteAudioSetup s)
    {
        if (_vm == null) return;
        _applyingSetup = true;
        try { ApplySetupCore(s); }
        finally { _applyingSetup = false; }
    }

    private bool _applyingSetup;

    private void ApplySetupCore(RemoteAudio.RemoteAudioSetup s)
    {
        // 1. The saved Remote settings for that path take the setup's values ...
        if (s.Digital && s.Rade)
        {
            SpectrumWaterfallSettings.RemoteRadePlayDeviceName = s.PlayDevice;
            SpectrumWaterfallSettings.RemoteRadeMicDeviceName = s.MicDevice;
            SpectrumWaterfallSettings.RemoteRadeMicVolume = s.MicVolume;
        }
        else if (s.Digital)
        {
            SpectrumWaterfallSettings.RemoteDigiPlayDeviceName = s.PlayDevice;
            SpectrumWaterfallSettings.RemoteDigiMicDeviceName = s.MicDevice;
            SpectrumWaterfallSettings.RemoteDigitalMicVolume = s.MicVolume;
        }
        else
        {
            SpectrumWaterfallSettings.RemotePlayDeviceName = s.PlayDevice;
            SpectrumWaterfallSettings.RemoteMicDeviceName = s.MicDevice;
            SpectrumWaterfallSettings.RemotePlayDeviceIndex = IndexOfDevice(RemoteAudio.RemoteAfEngine.PlayDevices, s.PlayDevice);
            SpectrumWaterfallSettings.RemoteMicDeviceIndex = IndexOfDevice(RemoteAudio.RemoteAfEngine.MicDevices, s.MicDevice);
            SpectrumWaterfallSettings.RemoteMicVolume = s.MicVolume;
        }
        SpectrumWaterfallSettings.RemotePlayVolume = s.PlayVolume;
        SpectrumWaterfallSettings.RemotePlayMute = s.Mute;
        SaveSettings();

        // 2. ... then the path switch (or a restart on the same path) picks the devices up.
        bool rade = s.Digital && s.Rade;
        if (rade && _vm.RemoteRadeV1 != s.RadeV1)
            _vm.RemoteRadeV1 = s.RadeV1;
        if (s.Digital && _vm.RemoteRadeAudio != rade)
            _vm.RemoteRadeAudio = rade;
        if (_vm.RemoteDigitalAudio != s.Digital)
        {
            _vm.RemoteDigitalAudio = s.Digital;   // restarts audio + CAT, calls RefreshPath
        }
        else
        {
            RefreshPath();
            _vm.RestartRemoteAfRx();
            _vm.RestartRemoteAfMic();
        }

        // 3. Window controls (their handlers apply to the running audio).
        PlayVolumeSlider.Value = s.PlayVolume;
        MicVolumeSlider.Value = s.MicVolume;
        MuteCheck.IsChecked = s.Mute;
        if (!s.Digital || s.Rade)
        {
            EqEnableCheck.IsChecked = s.EqOn;
            EqLowSlider.Value = s.EqLow;
            EqMidSlider.Value = s.EqMid;
            EqHighSlider.Value = s.EqHigh;
            ApplyEq();
        }
        if (s.Digital && s.Rade && s.HasTxEq)   /* setups saved before 12.15.2 keep the current Mic EQ */
        {
            TxEqEnableCheck.IsChecked = s.TxEqOn;
            TxEqLowSlider.Value = s.TxEqLow;
            TxEqMidSlider.Value = s.TxEqMid;
            TxEqHighSlider.Value = s.TxEqHigh;
            ApplyTxEq();
        }
        if (s.Digital && s.Rade && s.HasTxAgc)   /* setups saved before the AGC keep the current choice */
            TxAgcCheck.IsChecked = s.TxAgcOn;
        if (_vm.RemoteAf != null)
        {
            _vm.RemoteAf.PlayVolume = s.PlayVolume / 100f;
            _vm.RemoteAf.MicVolume = s.MicVolume / 100f;
            _vm.RemoteAf.PlayMuted = s.Mute;
        }

        _lastSetup = s.Name;
        PersistSetups();
        NoteSetupUsed(s);
        AppendLog($"Setup \"{s.Name}\": {(s.Digital ? (s.Rade ? (s.RadeV1 ? "Digital + RADE V1" : "Digital + RADE V2") : "Digital") : "Phones")}, play {Show(s.PlayDevice)}, mic {Show(s.MicDevice)}");
    }

    private static string Show(string device) => device.Length > 0 ? device : "(default)";

    private static int IndexOfDevice(IReadOnlyList<(int Index, string Name)> devs, string name)
    {
        foreach (var d in devs)
            if (string.Equals(d.Name, name, StringComparison.OrdinalIgnoreCase))
                return d.Index;
        return -1;
    }

    /// <summary>What the window shows now, as a setup.</summary>
    private RemoteAudio.RemoteAudioSetup CurrentAsSetup(string name)
    {
        bool digi = _vm?.RemoteDigitalAudio == true;
        bool noEq = digi && _vm?.RemoteRadeAudio != true;   /* plain Digital keeps no EQ */
        return new RemoteAudio.RemoteAudioSetup
        {
            Name = name,
            Digital = digi,
            Rade = digi && _vm?.RemoteRadeAudio == true,
            RadeV1 = digi && _vm?.RemoteRadeAudio == true && _vm.RemoteRadeV1,
            PlayDevice = (PlayDeviceCombo.SelectedItem as ComboBoxItem)?.Content as string ?? "",
            MicDevice = (MicDeviceCombo.SelectedItem as ComboBoxItem)?.Content as string ?? "",
            PlayVolume = (int)PlayVolumeSlider.Value,
            MicVolume = (int)MicVolumeSlider.Value,
            Mute = MuteCheck.IsChecked == true,
            EqOn = noEq ? false : EqEnableCheck.IsChecked == true,
            EqLow = noEq ? 0 : (float)EqLowSlider.Value,
            EqMid = noEq ? 0 : (float)EqMidSlider.Value,
            EqHigh = noEq ? 0 : (float)EqHighSlider.Value,
            HasTxEq = digi && _vm?.RemoteRadeAudio == true,
            TxEqOn = TxEqEnableCheck.IsChecked == true,
            TxEqLow = (float)TxEqLowSlider.Value,
            TxEqMid = (float)TxEqMidSlider.Value,
            TxEqHigh = (float)TxEqHighSlider.Value,
            HasTxAgc = digi && _vm?.RemoteRadeAudio == true,
            TxAgcOn = TxAgcCheck.IsChecked == true,
        };
    }

    private void SetupSave_Click(object sender, RoutedEventArgs e)
    {
        if (SetupCombo.SelectedItem is not RemoteAudio.RemoteAudioSetup s)
        {
            SetupSaveAs_Click(sender, e);
            return;
        }
        int i = _setups.IndexOf(s);
        var now = CurrentAsSetup(s.Name);
        _setups[i] = now;
        _lastSetup = now.Name;
        PersistSetups();
        NoteSetupUsed(now);
        FillSetupCombo(now.Name);
        AppendLog($"Setup \"{now.Name}\" saved.");
    }

    private void SetupSaveAs_Click(object sender, RoutedEventArgs e)
    {
        string? name = Controls.UiAppearancePanel.PromptForName(this, "Name for the new setup:", "Save setup")?.Trim();
        if (string.IsNullOrEmpty(name)) return;
        name = name.Replace("|", "/");
        var now = CurrentAsSetup(name);
        int i = _setups.FindIndex(x => string.Equals(x.Name, name, StringComparison.OrdinalIgnoreCase));
        if (i >= 0)
        {
            if (MessageBox.Show(this, $"A setup named \"{name}\" exists. Replace it?", "Save setup",
                    MessageBoxButton.YesNo, MessageBoxImage.Question) != MessageBoxResult.Yes)
                return;
            _setups[i] = now;
        }
        else
        {
            _setups.Add(now);
        }
        _lastSetup = name;
        PersistSetups();
        NoteSetupUsed(now);
        FillSetupCombo(name);
        AppendLog($"Setup \"{name}\" saved.");
    }

    private void SetupDelete_Click(object sender, RoutedEventArgs e)
    {
        if (SetupCombo.SelectedItem is not RemoteAudio.RemoteAudioSetup s) return;
        if (MessageBox.Show(this, $"Delete the setup \"{s.Name}\"?", "Delete setup",
                MessageBoxButton.YesNo, MessageBoxImage.Question) != MessageBoxResult.Yes)
            return;
        _setups.Remove(s);
        if (string.Equals(_lastSetup, s.Name, StringComparison.OrdinalIgnoreCase))
            _lastSetup = "";
        PersistSetups();
        FillSetupCombo(_lastSetup);
        AppendLog($"Setup \"{s.Name}\" deleted.");
    }

    private static void SaveSettings()
    {
        try { SpectrumWaterfallSettings.Save(); } catch { /* best-effort */ }
    }

    /// <summary>Mouse wheel over a slider: one notch = SmallChange, Ctrl = LargeChange; lands on whole steps.</summary>
    private void Slider_PreviewMouseWheel(object sender, System.Windows.Input.MouseWheelEventArgs e)
    {
        if (sender is not System.Windows.Controls.Slider slider || !slider.IsEnabled) return;
        double step = System.Windows.Input.Keyboard.Modifiers.HasFlag(System.Windows.Input.ModifierKeys.Control)
            ? (slider.LargeChange > 0 ? slider.LargeChange : 5)
            : (slider.SmallChange > 0 ? slider.SmallChange : 1);
        double v = System.Math.Round((slider.Value + (e.Delta > 0 ? step : -step)) / step) * step;
        slider.Value = System.Math.Clamp(v, slider.Minimum, slider.Maximum);
        e.Handled = true;
    }
}
