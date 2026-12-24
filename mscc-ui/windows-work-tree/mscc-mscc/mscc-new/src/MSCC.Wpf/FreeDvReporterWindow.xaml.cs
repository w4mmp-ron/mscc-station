using System.ComponentModel;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Data;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Threading;
using MSCC.Wpf.Reporter;
using MSCC.Wpf.ViewModels;

namespace MSCC.Wpf;

/// <summary>
/// FreeDV Reporter station list (Ron 2026-12-07). Shows only stations on the band the client
/// is on (follows band changes, no band picker), sorted by the column last clicked (sticky, FDVR_SORT), transmitting rows red.
/// Double-click tunes the active VFO to the station's frequency; right-click opens its QRZ.com page. Callsign / grid / REPORT are
/// saved in MSCC_Client.ini (FDVR_*).
/// </summary>
public partial class FreeDvReporterWindow : Window
{
    private static FreeDvReporterWindow? _open;

    /// <summary>True while the window is open (the reporter then stays connected to view).</summary>
    public static bool IsOpen => _open != null;

    /// <summary>Raised when the window opens or closes (REPORTER button lights while open).</summary>
    public static event Action? OpenChanged;

    /// <summary>REPORTER button: opens the window, or closes it when it is already open.</summary>
    /// The open / closed state is remembered (FDVR_OPEN) and restored with the Remote window.
    public static void Toggle(Window owner, MainViewModel vm)
    {
        if (_open != null) { _open.Close(); return; }   // Closed handler clears FDVR_OPEN
        ShowFor(owner, vm);
    }

    /// <summary>RADE started: bring the reporter back if it was running when MSCC was last closed (2026-12-10).</summary>
    public static void RestoreIfSticky(Window owner, MainViewModel vm)
    {
        if (SpectrumWaterfallSettings.FdvrOpen && _open == null) ShowFor(owner, vm);
    }

    /// <summary>Set first thing in MainWindow_Closing: MSCC is shutting down, so the reporter
    /// closing with it must not clear the sticky open state (FDVR_OPEN).</summary>
    public static bool AppClosing { get; set; }

    private static bool _hidingForRadeOff;

    /// <summary>RADE turned off (12.11.3, Ron 2026-12-11): close the window but keep it sticky
    /// (FDVR_OPEN stays 1), so it comes back when RADE is turned on again.</summary>
    public static bool HideForRadeOff()
    {
        if (_open == null) return false;
        _hidingForRadeOff = true;
        try { _open.Close(); } finally { _hidingForRadeOff = false; }
        return true;
    }

    private readonly MainViewModel _vm;
    private readonly ListCollectionView _view;
    private readonly DispatcherTimer _timer;
    private string _band = "";
    private bool _loading;

    /// <summary>Opens the window, or brings it to the front.</summary>
    public static void ShowFor(Window owner, MainViewModel vm)
    {
        if (_open != null)
        {
            if (_open.WindowState == WindowState.Minimized) _open.WindowState = WindowState.Normal;
            _open.Activate();
            return;
        }
        _open = new FreeDvReporterWindow(vm) { Owner = owner };
        _open.Show();
        if (!SpectrumWaterfallSettings.FdvrOpen)
        {
            SpectrumWaterfallSettings.FdvrOpen = true;
            try { SpectrumWaterfallSettings.Save(); } catch { /* best-effort */ }
        }
        OpenChanged?.Invoke();
    }

    private FreeDvReporterWindow(MainViewModel vm)
    {
        InitializeComponent();
        _vm = vm;

        _loading = true;
        CallsignBox.Text = SpectrumWaterfallSettings.FdvrCallsign;
        GridBox.Text = SpectrumWaterfallSettings.FdvrGrid;
        MyMessageBox.Text = SpectrumWaterfallSettings.FdvrMessage;
        ReportCheck.IsChecked = SpectrumWaterfallSettings.FdvrReport;
        BandOnlyCheck.IsChecked = SpectrumWaterfallSettings.FdvrBandOnly;
        _loading = false;

        double l = SpectrumWaterfallSettings.FdvrLeft, t = SpectrumWaterfallSettings.FdvrTop;
        if (!double.IsNaN(l) && !double.IsNaN(t) &&
            l > SystemParameters.VirtualScreenLeft - 50 && l < SystemParameters.VirtualScreenLeft + SystemParameters.VirtualScreenWidth - 50 &&
            t > SystemParameters.VirtualScreenTop - 20 && t < SystemParameters.VirtualScreenTop + SystemParameters.VirtualScreenHeight - 50)
        {
            Left = l; Top = t;
        }
        else
        {
            WindowStartupLocation = WindowStartupLocation.CenterOwner;
        }
        if (!double.IsNaN(SpectrumWaterfallSettings.FdvrWidth) && SpectrumWaterfallSettings.FdvrWidth >= MinWidth)
            Width = SpectrumWaterfallSettings.FdvrWidth;
        if (!double.IsNaN(SpectrumWaterfallSettings.FdvrHeight) && SpectrumWaterfallSettings.FdvrHeight >= MinHeight)
            Height = SpectrumWaterfallSettings.FdvrHeight;

        var rep = _vm.FreeDvReporter;
        _view = new ListCollectionView(rep.Stations)
        {
            Filter = o => o is FreeDvStation s && OnOurBand(s),
            IsLiveFiltering = true,
            IsLiveSorting = true,
        };
        _view.LiveFilteringProperties.Add(nameof(FreeDvStation.FreqHz));
        StationGrid.ItemsSource = _view;
        LoadSort();

        rep.StatusChanged += UpdateStatus;
        rep.Stations.CollectionChanged += Stations_CollectionChanged;

        _timer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1) };
        _timer.Tick += (_, _) => CheckBand();
        _timer.Start();
        CheckBand();
        UpdateStatus();

        Closed += (_, _) =>
        {
            _timer.Stop();
            rep.StatusChanged -= UpdateStatus;
            rep.Stations.CollectionChanged -= Stations_CollectionChanged;
            SaveSettings();
            SpectrumWaterfallSettings.FdvrLeft = Left;
            SpectrumWaterfallSettings.FdvrTop = Top;
            SpectrumWaterfallSettings.FdvrWidth = Width;
            SpectrumWaterfallSettings.FdvrHeight = Height;
            // Closed by the user (REPORTER button or X): not sticky any more. Closed by MSCC
            // shutting down: stays sticky, reopens next time.
            if (!AppClosing && !_hidingForRadeOff) SpectrumWaterfallSettings.FdvrOpen = false;
            SpectrumWaterfallSettings.Save();
            _open = null;
            OpenChanged?.Invoke();
        };
    }

    private string CurrentBand() =>
        MainViewModel.GetBandNameForFrequency(_vm.RadioState.ActiveVfo.FrequencyHz);

    private bool OnOurBand(FreeDvStation s) =>
        !SpectrumWaterfallSettings.FdvrBandOnly ||
        s.FreqHz > 0 && _band != "?" && _band != "gen" &&
        string.Equals(MainViewModel.GetBandNameForFrequency(s.FreqHz), _band, StringComparison.OrdinalIgnoreCase);

    /// <summary>Band followed from the active VFO; the list refilters when it changes.</summary>
    private void CheckBand()
    {
        string b = CurrentBand();
        if (b != _band)
        {
            _band = b;
            _view.Refresh();
        }
        UpdateStatus();
    }

    private void UpdateStatus()
    {
        var rep = _vm.FreeDvReporter;
        string bandText = _band is "?" or "gen" or "" ? "no amateur band" : _band;
        string report = "";
        if (SpectrumWaterfallSettings.FdvrReport)
        {
            if (CallsignBox.Text.Trim().Length == 0 || GridBox.Text.Trim().Length == 0)
                report = "   ·   REPORT needs callsign and grid";
            else if (!_vm.FreeDvRadeActive)
                report = "   ·   REPORT waits for RADE voice (Remote window)";
        }
        string msg = "";
        if (SpectrumWaterfallSettings.FdvrMessage.Length > 0 && !rep.Reporting)
            msg = SpectrumWaterfallSettings.FdvrReport ? "   ·   Message waits for reporting" : "   ·   Message needs REPORT ticked";
        if (!SpectrumWaterfallSettings.FdvrBandOnly) bandText = "all bands";
        StatusText.Text = $"{rep.Status}   ·   {bandText}: {_view.Count} station{(_view.Count == 1 ? "" : "s")}{report}{msg}";
        Title = $"FreeDV Reporter - {bandText}";
    }

    private void SaveSettings()
    {
        if (_loading) return;
        SpectrumWaterfallSettings.FdvrCallsign = CallsignBox.Text.Trim().ToUpperInvariant();
        SpectrumWaterfallSettings.FdvrGrid = GridBox.Text.Trim();
        SpectrumWaterfallSettings.FdvrReport = ReportCheck.IsChecked == true;
    }

    private void Settings_LostFocus(object sender, RoutedEventArgs e)
    {
        SaveSettings();
        SpectrumWaterfallSettings.Save();
        UpdateStatus();
    }

    private void Report_Changed(object sender, RoutedEventArgs e)
    {
        if (_loading) return;
        SaveSettings();
        SpectrumWaterfallSettings.Save();
        UpdateStatus();
    }

    // ---- Our message (Ron 2026-12-23): goes out on SEND or Enter only, not while typing.
    // The 250 ms reporter tick passes it on; kept in FDVR_MSG and sent again at the next connect.

    private void SetMyMessage(string text)
    {
        text = FreeDvReporterClient.CleanMessage(text).TrimEnd(';', ' ');
        MyMessageBox.Text = text;
        MyMessageBox.CaretIndex = text.Length;
        SpectrumWaterfallSettings.FdvrMessage = text;
        SpectrumWaterfallSettings.Save();
        UpdateStatus();
    }

    private void MessageSend_Click(object sender, RoutedEventArgs e) => SetMyMessage(MyMessageBox.Text);

    private void MessageClear_Click(object sender, RoutedEventArgs e) => SetMyMessage("");

    private void Message_KeyDown(object sender, KeyEventArgs e)
    {
        if (e.Key != Key.Enter) return;
        e.Handled = true;
        SetMyMessage(MyMessageBox.Text);
    }

    private void BandOnly_Changed(object sender, RoutedEventArgs e)
    {
        if (_loading) return;
        SpectrumWaterfallSettings.FdvrBandOnly = BandOnlyCheck.IsChecked == true;
        SpectrumWaterfallSettings.Save();
        _view.Refresh();
        UpdateStatus();
    }

    // ---- Sticky sort (Ron 2026-12-08): the column + direction clicked is kept while stations
    // update (live sorting on that column, frequency second) and saved as FDVR_SORT.

    private const string FreqMember = nameof(FreeDvStation.FreqHz);

    private void LoadSort()
    {
        string member = FreqMember;
        var dir = ListSortDirection.Ascending;
        var parts = (SpectrumWaterfallSettings.FdvrSort ?? "").Split(',');
        if (parts.Length == 2 && StationGrid.Columns.Any(c => c.SortMemberPath == parts[0].Trim()))
        {
            member = parts[0].Trim();
            if (parts[1].Trim().Equals("D", StringComparison.OrdinalIgnoreCase)) dir = ListSortDirection.Descending;
        }
        ApplySort(member, dir);
    }

    private void ApplySort(string member, ListSortDirection dir)
    {
        using (_view.DeferRefresh())
        {
            _view.SortDescriptions.Clear();
            _view.LiveSortingProperties.Clear();
            _view.SortDescriptions.Add(new SortDescription(member, dir));
            _view.LiveSortingProperties.Add(member);
            if (member != FreqMember)
            {
                _view.SortDescriptions.Add(new SortDescription(FreqMember, ListSortDirection.Ascending));
                _view.LiveSortingProperties.Add(FreqMember);
            }
        }
        foreach (var c in StationGrid.Columns)
            c.SortDirection = c.SortMemberPath == member ? dir : null;
    }

    private void StationGrid_Sorting(object sender, DataGridSortingEventArgs e)
    {
        e.Handled = true;   // we sort the view ourselves so live sorting follows the column
        string member = e.Column.SortMemberPath;
        if (string.IsNullOrEmpty(member)) return;
        var dir = e.Column.SortDirection == ListSortDirection.Ascending
            ? ListSortDirection.Descending : ListSortDirection.Ascending;
        ApplySort(member, dir);
        SpectrumWaterfallSettings.FdvrSort = $"{member},{(dir == ListSortDirection.Descending ? "D" : "A")}";
        SpectrumWaterfallSettings.Save();
    }

    /// <summary>The station whose row was clicked; null for the header, scroll bar or empty space.</summary>
    private static FreeDvStation? StationAt(MouseButtonEventArgs e)
    {
        var dep = e.OriginalSource as DependencyObject;
        while (dep != null && dep is not DataGridRow)
            dep = dep is Visual or System.Windows.Media.Media3D.Visual3D ? VisualTreeHelper.GetParent(dep) : LogicalTreeHelper.GetParent(dep);
        return (dep as DataGridRow)?.Item as FreeDvStation;
    }

    /// <summary>Right-click a station: its QRZ.com page in the web browser (Ron 2026-12-24). Does not tune.</summary>
    private void StationGrid_MouseRightButtonUp(object sender, MouseButtonEventArgs e)
    {
        if (StationAt(e) is not { } st) return;
        e.Handled = true;
        string? url = QrzLink.For(st.Callsign);
        if (url == null)
        {
            StatusText.Text = "No QRZ page: not a callsign.";
            return;
        }
        try
        {
            System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(url) { UseShellExecute = true });
        }
        catch (Exception ex)
        {
            StatusText.Text = "Can't open the web browser.";
            _vm.MonitorTextBoxText($" FreeDV Reporter: can't open {url}: {ex.Message}");
        }
    }

    private void StationGrid_MouseDoubleClick(object sender, MouseButtonEventArgs e)
    {
        // Left button only: a right double-click opens QRZ and must not tune.
        if (e.ChangedButton != MouseButton.Left || StationAt(e) is not { } st) return;
        if (st.FreqHz <= 0) return;
        if (!_vm.IsRadioRunning)
        {
            StatusText.Text = "Not connected to the radio - can't tune.";
            return;
        }
        _vm.TuneToFrequency(st.FreqHz);
        _vm.MonitorTextBoxText($" FreeDV Reporter: tuned to {st.Callsign} {st.FrequencyText} MHz");
    }

    private void Stations_CollectionChanged(object? sender, System.Collections.Specialized.NotifyCollectionChangedEventArgs e) => UpdateStatus();
}
