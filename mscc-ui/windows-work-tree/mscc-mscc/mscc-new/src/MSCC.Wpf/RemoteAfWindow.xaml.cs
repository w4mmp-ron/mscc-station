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
            if (s_height is double h && h >= MinHeight)
                Height = h;
        }
        CopyChromeFromOwner();
    }

    private void CopyChromeFromOwner()
    {
        if (Owner is not MainWindow mw)
            return;
        string[] keys =
        {
            "UiWindowBackgroundBrush", "UiPanelBackgroundBrush", "UiPrimaryTextBrush",
            "UiMutedTextBrush", "UiButtonFaceBrush", "UiButtonBorderBrush",
            "UiButtonHoverBrush", "UiButtonHoverBorderBrush", "UiButtonPressedBrush",
            "UiButtonTextBrush",
        };
        foreach (string key in keys)
        {
            if (mw.Resources[key] is SolidColorBrush b)
                Resources[key] = b;
        }
        if (Resources["UiWindowBackgroundBrush"] is SolidColorBrush win)
            Background = win;
    }

    private void OnLoaded(object sender, RoutedEventArgs e)
    {
        try
        {
            _vm = DataContext as MainViewModel;
            if (_vm == null)
            {
                LogBox.Text = "No ViewModel — popup still opened.";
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

            _vm.RemoteAfLog += AppendLog;
            RefreshPath();
            LoadSetups();
            _ready = true;
            ApplyEq();
            StatusText.Text = _vm.RemoteAf?.Status ?? "—";
            _radeTimer.Tick += (_, _) => UpdateRadeStatus();
            FreeDvReporterWindow.OpenChanged += UpdateReporterButton;
            UpdateReporterButton();
            _radeTimer.Start();
        }
        catch (Exception ex)
        {
            _ready = true;
            LogBox.Text = "Popup load error: " + ex.Message;
        }
    }

    private void UpdateRadeStatus()
    {
        string s = _vm?.RemoteAf?.RadeStatus ?? "";
        RadeStatusText.Text = s;
        RadeStatusText.Visibility = s.Length > 0 ? Visibility.Visible : Visibility.Collapsed;
        string sync = _vm?.RemoteAf?.RadeSyncLine ?? "";
        RadeSyncText.Text = sync;
        RadeSyncText.Visibility = sync.Length > 0 ? Visibility.Visible : Visibility.Collapsed;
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

    /// <summary>REPORTER lit green (like Connect) while the reporter window is open.</summary>
    private void UpdateReporterButton()
    {
        if (FreeDvReporterWindow.IsOpen)
        {
            ReporterButton.Background = new SolidColorBrush(Color.FromRgb(0x2E, 0x7D, 0x32));
            ReporterButton.Foreground = Brushes.White;
        }
        else
        {
            ReporterButton.ClearValue(BackgroundProperty);
            ReporterButton.ClearValue(ForegroundProperty);
        }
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
        FreeDvReporterWindow.OpenChanged -= UpdateReporterButton;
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
            _vm.RemoteAfLog -= AppendLog;
        _vm = null;
    }

    /// <summary>R-Phones vs R-Digital chrome: VAC devices, hide EQ.</summary>
    public void RefreshPath()
    {
        if (_vm == null) return;
        bool digi = _vm.RemoteDigitalAudio;
        bool rade = digi && _vm.RemoteRadeAudio;
        string rn = _vm.RadeVersionName;
        Title = rade ? "Remote Digital - " + rn : digi ? "Remote Digital" : "Remote Phones";
        TitleBlock.Text = rade ? "REMOTE DIGITAL - " + rn : digi ? "REMOTE DIGITAL" : "REMOTE PHONES";
        RxHeading.Text = rade ? rn + " RX (decoded speech)" : digi ? "DIGITAL RX" : "PHONES RX";
        MicHeading.Text = rade ? rn + " MIC TX" : digi ? "DIGITAL MIC TX" : "MIC TX";
        VacHint.Text = rade
            ? rn + ": radio in USB, Play = your headset, Mic = your microphone, talk with PTT. Set Mic vol so ALC just moves. Tip: save this as a setup named RADE."
            : digi
            ? "WSJT-X: TS-2000, CAT on the COM in Settings, PTT as on the CAT line below, audio CABLE Output / CABLE Input, Tx ~1500 Hz. Play=CABLE Input, Mic=CABLE Output."
            : "";
        RadeCheck.Visibility = digi ? Visibility.Visible : Visibility.Collapsed;
        RadeVersionCombo.Visibility = digi ? Visibility.Visible : Visibility.Collapsed;
        VacHint.Visibility = digi ? Visibility.Visible : Visibility.Collapsed;
        string catPort = _vm.RemoteCat?.PortName ?? CommPortConfig.Load().PortName;
        bool catOpen = _vm.RemoteCat?.IsOpen == true;
        CatHint.Text = !digi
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
        EqPanel.Visibility = digi ? Visibility.Collapsed : Visibility.Visible;
        MuteCheck.Content = digi ? "Mute digital play" : "Mute phones";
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
        _ready = wasReady;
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

    private void AppendLog(string line)
    {
        Dispatcher.BeginInvoke(() =>
        {
            LogBox.AppendText(line + Environment.NewLine);
            LogBox.ScrollToEnd();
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
        if (TryApplyLastSetup(digi))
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
        if (!_ready || _vm?.RemoteAf == null) return;
        bool on = EqEnableCheck.IsChecked == true;
        float lo = (float)EqLowSlider.Value;
        float mid = (float)EqMidSlider.Value;
        float hi = (float)EqHighSlider.Value;
        _vm.RemoteAf.ApplyEq(on, lo, mid, hi);
        SpectrumWaterfallSettings.RemoteEqEnabled = on;
        SpectrumWaterfallSettings.RemoteEqLowDb = lo;
        SpectrumWaterfallSettings.RemoteEqMidDb = mid;
        SpectrumWaterfallSettings.RemoteEqHighDb = hi;
        SaveSettings();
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
        FillSetupCombo(_lastSetup);
    }

    private void FillSetupCombo(string select)
    {
        _fillingSetups = true;
        try
        {
            SetupCombo.Items.Clear();
            foreach (var s in _setups)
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
        if (!s.Digital)
        {
            EqEnableCheck.IsChecked = s.EqOn;
            EqLowSlider.Value = s.EqLow;
            EqMidSlider.Value = s.EqMid;
            EqHighSlider.Value = s.EqHigh;
            ApplyEq();
        }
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
            EqOn = !digi && EqEnableCheck.IsChecked == true,
            EqLow = digi ? 0 : (float)EqLowSlider.Value,
            EqMid = digi ? 0 : (float)EqMidSlider.Value,
            EqHigh = digi ? 0 : (float)EqHighSlider.Value,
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
