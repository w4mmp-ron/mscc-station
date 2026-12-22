using System;

namespace MSCC.Wpf.ViewModels;

/// <summary>
/// Transmit time limit (2026-12-22). ms-sdr counts and unkeys, whoever keyed it; here only the setting
/// and switching PTT / TUN / VOX off when it happened.
/// </summary>
public partial class MainViewModel
{
    private int _txTimeLimitMinutes = Math.Clamp(SpectrumWaterfallSettings.TxTimeLimitMinutes, 0, 30);

    /// <summary>Minutes, 0 = off (TX_TIME_LIMIT_MIN).</summary>
    public int TxTimeLimitMinutes
    {
        get => _txTimeLimitMinutes;
        set
        {
            value = Math.Clamp(value, 0, 30);
            if (_txTimeLimitMinutes == value) return;
            _txTimeLimitMinutes = value;
            OnPropertyChanged();
            OnPropertyChanged(nameof(TxTimeLimitText));
            SpectrumWaterfallSettings.TxTimeLimitMinutes = value;
            SpectrumWaterfallSettings.Save();
            SendTxTimeLimitToServer();
        }
    }

    public string TxTimeLimitText => TxTimeLimitMinutes == 0 ? "Off" : $"{TxTimeLimitMinutes} min";

    private async void SendTxTimeLimitToServer()
    {
        try
        {
            if (IsConnected)
                await _radioService.SetTxTimeLimitAsync(TxTimeLimitMinutes);
        }
        catch (Exception ex)
        {
            MonitorTextBoxText($" Transmit time limit send error: {ex.Message}");
        }
    }

    private void OnTransmitStoppedByServer(bool voxSwitchedOff)
    {
        MonitorTextBoxText(" The server stopped transmit (time limit, or the radio does not answer)");
        if (voxSwitchedOff || _radeVoxKeyed) VoxOn = false;   // noise at the mic would key it again
        if (PttOn) PttOn = false;
        if (TuneMode) TuneMode = false;
        if (AutoTune) AutoTune = false;
        if (TxIqTxOn) StopTxIqCarrier();
        if (AmpCalTxOn || AmpCalCalibrating) StopAmpCalTuneCarrier("transmit time limit");
        if (PowerCalTxOn || PowerCalCalibrating)
        {
            if (PowerCalCalibrating)   // not saved: previous value back, as when leaving the tab
                _ = _radioService.SetBandPowerPowerAsync(Math.Clamp(_powerCalPreviousReceivedStep, 0, 100));
            PowerCalTxOn = false;
            PowerCalCalibrating = false;
            _ = StopPowerCalTuneCarrierAsync();
        }
    }
}
