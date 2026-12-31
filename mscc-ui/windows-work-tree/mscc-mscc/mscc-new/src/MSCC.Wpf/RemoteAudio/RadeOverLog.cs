using System.Collections.Concurrent;
using System.Globalization;

namespace MSCC.Wpf.RemoteAudio;

/// <summary>
/// One log line per received RADE over (Ron 2026-12-22: voice heard but no callsign shown): time in
/// sync, sync drops, longest piece without a drop (V2 needs about 5 s for a callsign and starts
/// again after a drop), SNR, and the callsign or "no call". An over ends after 2 s without sync;
/// less than 1 s of sync in all is not logged. Push: playback thread; TryRead: any thread.
/// </summary>
internal sealed class RadeOverLog
{
    private const int Rate = 8000;              // modem samples per second
    private const int EndGap = 2 * Rate;
    private const int MinSync = Rate;

    private readonly ConcurrentQueue<string> _lines = new();
    private bool _inOver;
    private bool _inSync;
    private long _sync, _piece, _longest, _gap;
    private int _drops;
    private double _snrSum, _snrMin, _snrMax;   // sum weighted by samples
    private string _calls = "";

    /// <summary>For the recorder (playback thread): in an over now, and the callsigns decoded in it.</summary>
    public bool InOver => _inOver;
    public string Calls => _calls;

    /// <summary>After every modem frame. call = a callsign decoded in this frame, else null.</summary>
    public void Push(bool sync, float snrDb, int samples, string? call)
    {
        if (sync)
        {
            if (!_inOver)
            {
                _inOver = true;
                _sync = _longest = 0;
                _drops = 0;
                _snrSum = 0; _snrMin = double.MaxValue; _snrMax = double.MinValue;
                _calls = "";
                _inSync = false;
            }
            else if (!_inSync) _drops++;
            if (!_inSync) _piece = 0;
            _inSync = true;
            _gap = 0;
            _sync += samples;
            _piece += samples;
            if (_piece > _longest) _longest = _piece;
            _snrSum += (double)snrDb * samples;
            if (snrDb < _snrMin) _snrMin = snrDb;
            if (snrDb > _snrMax) _snrMax = snrDb;
        }
        if (!_inOver) return;
        // V1 sends its call in the last frame, when sync may already be gone
        if (!string.IsNullOrEmpty(call) && !(" " + _calls + " ").Contains(" " + call + " "))
            _calls = _calls.Length == 0 ? call : _calls + " " + call;
        if (sync) return;

        _inSync = false;
        _gap += samples;
        if (_gap < EndGap) return;
        _inOver = false;
        if (_sync < MinSync) return;
        _lines.Enqueue(string.Format(CultureInfo.InvariantCulture,
            "over {0:0.0} s in sync, {1} sync drop{2}, longest {3:0.0} s, SNR {4:0} dB ({5:0} to {6:0}), {7}",
            _sync / (double)Rate, _drops, _drops == 1 ? "" : "s", _longest / (double)Rate,
            _snrSum / _sync, _snrMin, _snrMax, _calls.Length > 0 ? "call " + _calls : "no call"));
    }

    public bool TryRead(out string line) => _lines.TryDequeue(out line!);
}
