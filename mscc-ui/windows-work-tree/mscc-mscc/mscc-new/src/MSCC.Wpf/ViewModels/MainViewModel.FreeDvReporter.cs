using System;
using System.Windows.Threading;
using MSCC.Wpf.RemoteAudio;
using MSCC.Wpf.Reporter;

namespace MSCC.Wpf.ViewModels;

/// <summary>
/// FreeDV Reporter (Ron 2026-12-07, minimal): while RADE (V1 or V2) is on and REPORT is ticked, tell
/// qso.freedv.org our dial frequency, transmit on/off ("RADEV1" / "RADEV2") and, about every 10 s in sync,
/// our receive SNR with the callsign decoded in this over, blank until there is one. The station window keeps a viewing connection while it is open.
/// </summary>
public partial class MainViewModel
{
    /// <summary>Mode name on FreeDV Reporter: RADEV1 or RADEV2, as chosen in the Remote window.</summary>
    private string FdvrMode => RemoteAf?.RadeV1 == true ? "RADEV1" : "RADEV2";
    private const int FdvrTickMs = 250;
    private const int FdvrRxEveryTicks = 40;          // 10 s
    private static readonly TimeSpan FdvrFreqSettle = TimeSpan.FromSeconds(1);

    private DispatcherTimer? _fdvrTimer;
    private long _fdvrPendingFreq = -1;
    private DateTime _fdvrFreqSince;
    private int _fdvrSyncTicks;

    /// <summary>The one FreeDV Reporter connection (station list for the window).</summary>
    public FreeDvReporterClient FreeDvReporter { get; private set; } = null!;

    private void StartFreeDvReporter()
    {
        FreeDvReporter = new FreeDvReporterClient(MonitorTextBoxText);
        _fdvrTimer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(FdvrTickMs) };
        _fdvrTimer.Tick += (_, _) => FreeDvReporterTick();
        _fdvrTimer.Start();
    }

    private void StopFreeDvReporter()
    {
        _fdvrTimer?.Stop();
        _fdvrTimer = null;
        FreeDvReporter?.Dispose();
    }

    /// <summary>RADE (V1 or V2) is running on the remote audio path (receive and transmit).</summary>
    internal bool FreeDvRadeActive => IsRadioRunning && RemoteAudio && RemoteRadePath && RemoteAf?.RadeOn == true;

    private string? _radeCallSent;
    private float _fdvrLastSnr;
    private readonly OverCallsign _fdvrOverCall = new();
    private string? _radeLastLogged;
    private bool _radeSyncLostSinceLog = true;

    /// <summary>
    /// RADE callsign (2026-12-07, freedv-gui format): ours (the FreeDV Reporter callsign) goes out
    /// in V1's end of over, or streamed through each V2 over. One decoded from another station is
    /// logged (once per over: V2 decodes it again every few seconds while they talk) and, with
    /// REPORT on, every decode goes to FreeDV Reporter as heard with the last in-sync SNR, as
    /// freedv-gui does (keeps the station highlighted there).
    /// </summary>
    private void RadeCallsignTick(bool report)
    {
        if (RemoteAf?.RadeOn != true)
        {
            _fdvrOverCall.Clear();
            return;
        }
        string call = SpectrumWaterfallSettings.FdvrCallsign ?? "";
        if (call != _radeCallSent)
        {
            _radeCallSent = call;
            RadeSession.SetCallsign(call);
        }
        while (RemoteAf.TryReadRadeOver(out string over))
            MonitorTextBoxText($" {RemoteAf.RadeName}: {over}");
        bool inSync = RemoteAf.RadeRxInSync(out float inSyncSnr);
        if (inSync)
            _fdvrLastSnr = inSyncSnr;
        else
            _radeSyncLostSinceLog = true;
        string? heard = RadeSession.PollHeard();
        _fdvrOverCall.Tick(inSync, PttLit, RadioState.ActiveVfo.FrequencyHz, RemoteAf.RadeV1, heard);
        if (heard == null) return;
        int snr = (int)Math.Round(_fdvrLastSnr);
        // "Last heard" line in the Remote window (2026-12-10): screen updated on every decode;
        // the ini is written once per over / new call only (V2 repeats the call every ~4.5 s).
        SpectrumWaterfallSettings.RemoteRadeLastHeard = $"{heard} {DateTime.Now:HH:mm} SNR {snr} dB";
        if (heard != _radeLastLogged || _radeSyncLostSinceLog)
        {
            try { SpectrumWaterfallSettings.Save(); } catch { /* ini busy: shown anyway */ }
            _radeLastLogged = heard;
            _radeSyncLostSinceLog = false;
            RemoteAfLog?.Invoke($"{RemoteAf.RadeName}: heard {heard} (SNR {snr} dB)");
            MonitorTextBoxText($" {RemoteAf.RadeName}: heard {heard} (SNR {snr} dB)");
        }
        if (report)
            FreeDvReporter.SendReceive(heard, FdvrMode, snr);
    }

    private bool _fdvrRestoreDone;
    private bool _fdvrRadeWasOn;

    /// <summary>
    /// REPORTER sticky (Ron 2026-12-10): if the reporter was running when MSCC was last closed
    /// (FDVR_OPEN), start it again once per run, as soon as RADE is running and the main window
    /// is up. Not in RADE = it does not start. Closed by the user = FDVR_OPEN 0, stays closed.
    /// </summary>
    private void RestoreReporterIfSticky()
    {
        // 12.11.3 (Ron 2026-12-11): the reporter follows RADE. RADE off = window closed (still
        // sticky); RADE on again = it comes back if it was open. REPORTER pressed outside RADE
        // still opens it (only the on -> off change closes it).
        bool radeOn = RemoteAf?.RadeOn == true;
        if (radeOn != _fdvrRadeWasOn)
        {
            _fdvrRadeWasOn = radeOn;
            if (!radeOn)
            {
                if (FreeDvReporterWindow.HideForRadeOff())
                    MonitorTextBoxText(" FreeDV Reporter window closed: RADE off (reopens with RADE)");
                return;
            }
            _fdvrRestoreDone = false;   // RADE on again: bring it back if sticky
        }
        if (_fdvrRestoreDone || !radeOn) return;
        var owner = System.Windows.Application.Current?.MainWindow;
        if (owner == null || !owner.IsLoaded || !owner.IsVisible) return;
        _fdvrRestoreDone = true;
        if (!SpectrumWaterfallSettings.FdvrOpen || FreeDvReporterWindow.IsOpen) return;
        try
        {
            FreeDvReporterWindow.RestoreIfSticky(owner, this);
            MonitorTextBoxText(" FreeDV Reporter window reopened (RADE on, it was open)");
        }
        catch (Exception ex)
        {
            MonitorTextBoxText($" FreeDV Reporter window reopen FAILED: {ex.GetType().Name}: {ex.Message}");
        }
    }

    private void FreeDvReporterTick()
    {
        if (_vmDisposing) return;
        RestoreReporterIfSticky();
        bool report = SpectrumWaterfallSettings.FdvrReport && FreeDvRadeActive;
        bool connect = report || FreeDvReporterWindow.IsOpen;
        FreeDvReporter.SetMessage(SpectrumWaterfallSettings.FdvrMessage);
        FreeDvReporter.Configure(connect, report,
            SpectrumWaterfallSettings.FdvrCallsign, SpectrumWaterfallSettings.FdvrGrid,
            $"MSCC WPF {DisplayVersion}");
        RadeCallsignTick(report);
        if (!report)
        {
            _fdvrSyncTicks = 0;
            return;
        }

        // Frequency: send once it has stayed put for a second (no flood while tuning).
        long f = RadioState.ActiveVfo.FrequencyHz;
        var now = DateTime.UtcNow;
        if (f != _fdvrPendingFreq)
        {
            _fdvrPendingFreq = f;
            _fdvrFreqSince = now;
        }
        else if (f > 0 && now - _fdvrFreqSince >= FdvrFreqSettle)
        {
            FreeDvReporter.SetFrequency(f);
        }

        bool tx = PttLit;
        FreeDvReporter.SetTransmit(FdvrMode, tx);

        if (!tx && RemoteAf != null && RemoteAf.RadeRxInSync(out float snr))
        {
            _fdvrLastSnr = snr;
            if (_fdvrSyncTicks++ % FdvrRxEveryTicks == 0)
                FreeDvReporter.SendReceive(_fdvrOverCall.Call, FdvrMode, (int)Math.Round(snr));
        }
        else
        {
            _fdvrSyncTicks = 0;
        }
    }
}
