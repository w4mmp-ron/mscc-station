using System;
using System.Windows.Threading;
using MSCC.Wpf.RemoteAudio;
using MSCC.Wpf.Reporter;

namespace MSCC.Wpf.ViewModels;

/// <summary>
/// FreeDV Reporter (Ron 2026-12-07, minimal): while RADE (V1 or V2) is on and REPORT is ticked, tell
/// qso.freedv.org our dial frequency, transmit on/off ("RADEV1" / "RADEV2") and, about every 10 s in sync,
/// our receive SNR with a blank callsign (we don't decode callsigns yet, as freedv-gui does
/// for RADE without one). The station window keeps a viewing connection while it is open.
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

    /// <summary>
    /// RADE V1 callsign (2026-12-07, freedv-gui format): ours (the FreeDV Reporter callsign) goes
    /// into every end-of-over; one decoded from another station's end-of-over is logged and,
    /// with REPORT on, sent to FreeDV Reporter as heard with the last in-sync SNR.
    /// </summary>
    private void RadeCallsignTick(bool report)
    {
        if (RemoteAf?.RadeOn != true) return;
        string call = SpectrumWaterfallSettings.FdvrCallsign ?? "";
        if (call != _radeCallSent)
        {
            _radeCallSent = call;
            RadeSession.SetCallsign(call);
        }
        string? heard = RadeSession.PollHeard();
        if (heard == null) return;
        int snr = (int)Math.Round(_fdvrLastSnr);
        RemoteAfLog?.Invoke($"{RemoteAf.RadeName}: heard {heard} (SNR {snr} dB)");
        MonitorTextBoxText($" {RemoteAf.RadeName}: heard {heard} (SNR {snr} dB)");
        if (report)
            FreeDvReporter.SendReceive(heard, FdvrMode, snr);
    }

    private void FreeDvReporterTick()
    {
        if (_vmDisposing) return;
        bool report = SpectrumWaterfallSettings.FdvrReport && FreeDvRadeActive;
        bool connect = report || FreeDvReporterWindow.IsOpen;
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
                FreeDvReporter.SendReceive("", FdvrMode, (int)Math.Round(snr));
        }
        else
        {
            _fdvrSyncTicks = 0;
        }
    }
}
