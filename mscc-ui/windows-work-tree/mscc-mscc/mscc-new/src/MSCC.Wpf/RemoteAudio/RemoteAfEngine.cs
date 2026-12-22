using MSCC.Core.Protocol;

namespace MSCC.Wpf.RemoteAudio;

/// <summary>Operator-side MSA1 phones RX + mic TX (WASAPI / WaveIn).</summary>
public sealed class RemoteAfEngine : IDisposable
{
    private readonly JitterBuffer _jitter = new();
    private readonly UdpAudioReceiver _rx;
    private readonly RemotePhonePlayer _player;
    private readonly RemoteMicSender _mic;
    private bool _playerArmed;

    public RemoteAfEngine()
    {
        _rx = new UdpAudioReceiver(_jitter);
        _player = new RemotePhonePlayer(_jitter);
        _mic = new RemoteMicSender();
        _rx.Log += s => Log?.Invoke(s);
        _player.Log += s => Log?.Invoke(s);
        _mic.Log += s => Log?.Invoke(s);
        _rx.PacketAccepted += hdr =>
        {
            if (_playerArmed)
                return;
            _playerArmed = true;
            try
            {
                _player.Start((int)hdr.SampleRate, hdr.Channels, PlayDeviceIndex, JitterMs);
            }
            catch (Exception ex)
            {
                _playerArmed = false;
                Log?.Invoke("Play start failed: " + ex.Message);
            }
        };
    }

    public event Action<string>? Log;

    public int PlayDeviceIndex { get; set; } = -1;
    public int MicDeviceIndex { get; set; } = -1;
    public int JitterMs { get; set; } = 80;
    public int RxPort { get; set; } = MsccAudioProtocol.DefaultPort;
    public int TxPort { get; set; } = MsccAudioProtocol.DefaultTxPort;

    public float PlayVolume
    {
        get => _player.Volume;
        set => _player.Volume = value;
    }

    public bool PlayMuted
    {
        get => _player.Muted;
        set => _player.Muted = value;
    }

    private bool _transmitting;

    /// <summary>
    /// Remote Digital only. While not keyed the mic sends zeros, so the Pi transmit buffer
    /// is silence at key-down. While keyed, receive playback is silence and the mic stays
    /// zero for 400 ms after key-down, then rises to full over 5 ms. Packets stay on cadence.
    /// A repeat call does not restart the 400 ms window.
    /// </summary>
    public void ApplyDigitalGuard(bool inDigital, bool keyed)
    {
        bool transmitting = inDigital && keyed;
        bool rising = transmitting && !_transmitting;
        if (!inDigital)
        {
            _mic.CancelTxSilenceDump();
            _mic.CancelLevelRamp();
        }
        // Arm the dump before live samples are allowed, and silence the queue before playback resumes.
        if (rising)
            _mic.BeginTxSilenceDump();
        if (inDigital && !keyed)
            _mic.SetIdleSilence(true);
        if (transmitting != _transmitting)
        {
            _transmitting = transmitting;
            _player.TxSilence = transmitting;
        }
        _mic.SetIdleSilence(inDigital && !keyed);
    }

    public float MicVolume
    {
        get => _mic.Volume;
        set => _mic.Volume = value;
    }

    public PlaybackEq Eq => _player.Eq;
    public bool RxRunning => _rx.IsRunning;
    public bool MicRunning => _mic.IsRunning;
    public string Status =>
        $"RX: {(_rx.IsRunning ? "on" : "off")}  TX: {(_mic.IsRunning ? "on" : "off")}  buf={_player.BufferedMs} ms";

    private RadeSession? _rade;

    public bool RadeOn => _rade != null;

    /// <summary>"RADE V1" / "RADE V2" while RADE runs, else "RADE".</summary>
    public string RadeName => _rade?.Name ?? "RADE";

    /// <summary>The running session is RADE V1.</summary>
    public bool RadeV1 => _rade?.V1 == true;

    /// <summary>PTT released with RADE on: send the end-of-over frame after the current one.</summary>
    public void RadeEndOfOver() => _rade?.Tx.RequestEndOfOver();

    /// <summary>Key-down (or PTT again during the end-of-over hold): start a new RADE over.</summary>
    public void RadeResume() => _rade?.Tx.Resume();

    /// <summary>Unkeyed: the RADE encoder rests until the next key-down.</summary>
    public void RadeStop() => _rade?.Tx.Stop();

    /// <summary>RADE receive state for the window, or "" when RADE is off.</summary>
    public string RadeStatus => _rade != null ? RadeSession.Status() : "";

    /// <summary>RADE sync counters line for the window, or "" when RADE is off.</summary>
    public string RadeSyncLine => _rade != null ? _rade.Rx.GetSyncStats().ToString() : "";

    /// <summary>Real-time RADE mic line (peak / clipping into the encoder), "" when RADE is off.
    /// Each call starts a new measuring window (the Remote window polls every 0.5 s).</summary>
    public int PollRadeBarPeak(out bool transmitting)
    {
        transmitting = _rade?.Tx.InOver == true;
        return _rade != null ? _rade.Tx.PollBarPeak() : 0;
    }

    /// <summary>RADE VOX (12.13.7): peak mic sample into the encoder since the last call, 0 when RADE is off.</summary>
    public int PollRadeVoxPeak() => _rade != null ? _rade.Tx.PollVoxPeak() : 0;

    public string PollRadeMicLine(out bool clipped)
    {
        clipped = false;
        return _rade != null ? _rade.Tx.PollMicLine(out clipped) : "";
    }

    /// <summary>Clear the RADE sync counters (click on the counter line).</summary>
    public void ResetRadeSync() => _rade?.Rx.ResetSyncStats();

    /// <summary>Next finished received RADE over, for the log. False if there is none.</summary>
    public bool TryReadRadeOver(out string line)
    {
        line = "";
        return _rade != null && _rade.Rx.TryReadOver(out line);
    }

    /// <summary>RADE receive in sync, with SNR (dB). False when RADE is off or out of sync.</summary>
    public bool RadeRxInSync(out float snrDb)
    {
        snrDb = 0;
        return _rade != null && RadeSession.TryGetRx(out bool sync, out snrDb) && sync;
    }

    /// <summary>
    /// Turn RADE (V1 or V2) on or off for both directions. On: mic -> RADE modem audio, radio
    /// audio -> decoded speech. Changing V1 / V2 while on reopens RADE.
    /// keyed = transmitting now: the new encoder starts at once.
    /// Returns false (and logs why) if the RADE DLLs can't open.
    /// </summary>
    public bool SetRade(bool on, bool v1 = false, bool keyed = false)
    {
        if (!on && _rade == null)
            return true;
        if (on && _rade != null && _rade.V1 == v1)
            return true;
        if (_rade != null)
        {
            string was = _rade.Name;
            _mic.Rade = null;
            _player.Rade = null;
            _rade.Dispose();
            _rade = null;
            Log?.Invoke(was + " off");
            if (!on)
                return true;
        }
        string name = v1 ? "RADE V1" : "RADE V2";
        var session = RadeSession.Open(v1, out string error);
        if (session == null)
        {
            Log?.Invoke(name + " NOT started: " + error);
            return false;
        }
        if (keyed) session.Tx.Resume();
        _rade = session;
        _player.Rade = session.Rx;
        _mic.Rade = session.Tx;
        Log?.Invoke(name + " on: radio in USB, talk with PTT; phones are quiet until sync");
        return true;
    }

    public static IReadOnlyList<(int Index, string Name)> PlayDevices => RemotePhonePlayer.ListPlayDevices();
    public static IReadOnlyList<(int Index, string Name)> MicDevices => RemoteMicSender.ListCaptureDevices();

    public void StartRx()
    {
        _playerArmed = false;
        _rx.Start(RxPort);
    }

    public void StartMic(string txHost)
    {
        _mic.Start(txHost, TxPort, MicDeviceIndex);
    }

    public void Stop()
    {
        _playerArmed = false;
        try { _rx.Stop(); } catch { /* ignore */ }
        try { _player.Stop(); } catch { /* ignore */ }
        try { _mic.Stop(); } catch { /* ignore */ }
    }

    public void ApplyEq(bool enabled, float lowDb, float midDb, float highDb)
        => _player.Eq.ApplySettings(enabled, lowDb, midDb, highDb);

    public void Dispose()
    {
        Stop();
        SetRade(false);
    }
}
