using System;
using System.Windows.Threading;
using CommunityToolkit.Mvvm.Input;
using MSCC.Core.Domain;
using MSCC.Core.Protocol;

namespace MSCC.Wpf.ViewModels;

/// <summary>
/// VOX (Ron 2026-12-13, WPF 12.13): server VOX. The Settings tab sends on/off, threshold and hang time
/// to ms-sdr (CMD_VOX 0xD6, Windows ms-sdr 3.236 / Pi 3.233), which passes them to sdrcore-trans
/// (Windows 3.172 / Pi 3.170). trans listens to the mic it transmits from (local Phones mic, or this
/// PC's mic in Remote Phones), asks ms-sdr to key and unkey, and sends the mic level for the bar.
/// ms-sdr reports VOX transmit (0xD6 0x13): the PTT button lights but stays usable; pressing it then
/// makes it a hand-keyed transmit (ms-sdr lets VOX go), pressing it again unkeys.
/// Voice modes only (USB / LSB / AM / FM), not CW, Digital, RADE, TUNE or 2 TONE: trans checks that.
/// </summary>
public partial class MainViewModel
{
    public const double VoxFloorDb = -60;
    private const double VoxBarDecayDbPerTick = 2.0;   // 40 dB/s fall for the level bar (50 ms tick)

    private DispatcherTimer? _voxTimer;
    private double _voxReportedDb = VoxFloorDb;
    private DateTime _voxLevelAt;

    private bool _voxOn = SpectrumWaterfallSettings.VoxOn;
    private int _voxThresholdDb = Math.Clamp(SpectrumWaterfallSettings.VoxThresholdDb, -60, 0);
    private int _voxHangMs = Math.Clamp(SpectrumWaterfallSettings.VoxHangMs, 200, 2000) / 10 * 10;
    private double _voxLevelDb = VoxFloorDb;
    private string _voxStatusText = "";
    private bool _voxTransmitting;

    [RelayCommand]
    private void ToggleVox() => VoxOn = !VoxOn;

    /// <summary>VOX button lit = on (saved, VOX_ON).</summary>
    public bool VoxOn
    {
        get => _voxOn;
        set
        {
            if (_voxOn == value) return;
            _voxOn = value;
            OnPropertyChanged();
            SpectrumWaterfallSettings.VoxOn = value;
            SpectrumWaterfallSettings.Save();
            MonitorTextBoxText($" VOX {(value ? "on" : "off")}");
            _ = SendVoxAsync(Opcodes.VOX_SUB_ON, (byte)(value ? 1 : 0));
        }
    }

    /// <summary>Mic peak in dBFS (raw, before Mic Gain) that keys the transmitter: -60..0 (VOX_THRESHOLD_DB).</summary>
    public int VoxThresholdDb
    {
        get => _voxThresholdDb;
        set
        {
            value = Math.Clamp(value, -60, 0);
            if (_voxThresholdDb == value) return;
            _voxThresholdDb = value;
            OnPropertyChanged();
            SpectrumWaterfallSettings.VoxThresholdDb = value;
            SpectrumWaterfallSettings.Save();
            _ = SendVoxAsync(Opcodes.VOX_SUB_THRESHOLD, (byte)(-value));
        }
    }

    /// <summary>Quiet time before VOX unkeys: 200..2000 ms in 10 ms steps (VOX_HANG_MS).</summary>
    public int VoxHangMs
    {
        get => _voxHangMs;
        set
        {
            value = Math.Clamp(value, 200, 2000) / 10 * 10;
            if (_voxHangMs == value) return;
            _voxHangMs = value;
            OnPropertyChanged();
            SpectrumWaterfallSettings.VoxHangMs = value;
            SpectrumWaterfallSettings.Save();
            _ = SendVoxAsync(Opcodes.VOX_SUB_HANG, (byte)(value / 10));
        }
    }

    /// <summary>Mic level from the server for the Settings bar (dBFS, -60..0): fast rise, slow fall.</summary>
    public double VoxLevelDb
    {
        get => _voxLevelDb;
        private set
        {
            if (Math.Abs(_voxLevelDb - value) < 0.05) return;
            _voxLevelDb = value;
            OnPropertyChanged();
        }
    }

    /// <summary>One line next to the VOX button.</summary>
    public string VoxStatusText
    {
        get => _voxStatusText;
        private set
        {
            if (_voxStatusText == value) return;
            _voxStatusText = value;
            OnPropertyChanged();
        }
    }

    /// <summary>The server's VOX holds transmit (0xD6 0x13). Lights the PTT button.</summary>
    public bool VoxTransmitting
    {
        get => _voxTransmitting;
        private set
        {
            if (_voxTransmitting == value) return;
            _voxTransmitting = value;
            OnPropertyChanged();
            OnPropertyChanged(nameof(PttLit));
        }
    }

    private async System.Threading.Tasks.Task SendVoxAsync(byte sub, byte value)
    {
        try
        {
            if (IsConnected)
                await _radioService.SendVoxAsync(sub, value);
        }
        catch (Exception ex)
        {
            MonitorTextBoxText($" VOX send error: {ex.Message}");
        }
    }

    /// <summary>At connect: the servers start with VOX off, so send all three settings.</summary>
    private void SendVoxSettingsToServer()
    {
        _ = SendVoxAsync(Opcodes.VOX_SUB_THRESHOLD, (byte)(-VoxThresholdDb));
        _ = SendVoxAsync(Opcodes.VOX_SUB_HANG, (byte)(VoxHangMs / 10));
        _ = SendVoxAsync(Opcodes.VOX_SUB_ON, (byte)(VoxOn ? 1 : 0));
    }

    private void StartVox()
    {
        _radioService.VoxLevelReported += negDb => RunOnUi(() =>
        {
            _voxReportedDb = -Math.Clamp(negDb, 0, 60);
            _voxLevelAt = DateTime.UtcNow;
        });
        _radioService.VoxTransmitReported += on => RunOnUi(() =>
        {
            VoxTransmitting = on;
            MonitorTextBoxText($" VOX transmit {(on ? "on" : "off")} (server)");
        });
        _voxTimer = new DispatcherTimer(DispatcherPriority.Normal) { Interval = TimeSpan.FromMilliseconds(50) };
        _voxTimer.Tick += (_, _) => VoxTick();
        _voxTimer.Start();
    }

    private void VoxTick()
    {
        // No level for 0.5 s (VOX off, CW, link down): the bar falls to the floor.
        double db = (DateTime.UtcNow - _voxLevelAt).TotalMilliseconds < 500 ? _voxReportedDb : VoxFloorDb;
        VoxLevelDb = db >= _voxLevelDb ? db : Math.Max(db, _voxLevelDb - VoxBarDecayDbPerTick);

        if (!IsConnected && VoxTransmitting)
            VoxTransmitting = false;

        if (!VoxOn) { VoxStatusText = "VOX off."; return; }
        if (!IsConnected) { VoxStatusText = "VOX on, not connected."; return; }
        var mode = RadioState.ActiveVfo.Mode;
        bool digitalPath = RemoteAudio ? RemoteDigitalAudio : IsDigitalAudio;
        if (mode is not (RadioMode.USB or RadioMode.LSB or RadioMode.AM or RadioMode.FM) || TuneMode)
            VoxStatusText = "VOX on, idle: voice modes only (USB, LSB, AM, FM).";
        else if (digitalPath)
            VoxStatusText = "VOX on, idle: not on the Digital audio path.";
        else if (VoxTransmitting)
            VoxStatusText = "VOX transmitting.";
        else if (PttOn || TxSetByServer)
            VoxStatusText = "VOX on, transmit keyed another way.";
        else
            VoxStatusText = "VOX ready.";
    }
}
