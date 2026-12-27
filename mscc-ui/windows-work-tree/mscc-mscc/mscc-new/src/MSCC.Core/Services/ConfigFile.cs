using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading;
using MSCC.Core.Logging;

namespace MSCC.Core.Services;

/// <summary>
/// Every settings file of the client is written here.
/// - A file is replaced as a whole (temp file, flushed to disk, renamed), so a power cut leaves the old
///   or the new settings, never half a file.
/// - <see cref="Edit"/> never throws: a file held by a virus scanner or an editor used to close MSCC. The
///   change stays in memory and is tried again.
/// - Edits are written <see cref="DelayMs"/> after the first change, off the UI thread: tuning and
///   sliders save on every step.
/// </summary>
public static class ConfigFile
{
    public static int DelayMs { get; set; } = 500;
    public static int RetryMs { get; set; } = 2000;

    private static readonly UTF8Encoding Utf8 = new(encoderShouldEmitUTF8Identifier: false);
    private static readonly object _lock = new();      // the dictionaries
    private static readonly object _diskLock = new();  // one writer at a time; taken before _lock
    private static readonly object _editLock = new();  // two edits at once must not lose one; taken first
    private static readonly Dictionary<string, string> _pending = new(StringComparer.OrdinalIgnoreCase);
    private static readonly Dictionary<string, string> _last = new(StringComparer.OrdinalIgnoreCase);
    private static readonly HashSet<string> _failing = new(StringComparer.OrdinalIgnoreCase);
    private static Timer? _timer;
    private static bool _timerSet;
    private static bool _stopped;

    static ConfigFile() => AppDomain.CurrentDomain.ProcessExit += (_, _) => Flush();

    /// <summary>On disk, or edited and about to be written.</summary>
    public static bool Exists(string path)
    {
        lock (_lock)
            if (_pending.ContainsKey(path)) return true;
        return File.Exists(path);
    }

    /// <summary>The file's lines including edits not written yet. Missing file: empty.
    /// Throws only when the file can't be read and was never read before.</summary>
    public static List<string> ReadLines(string path) => SplitLines(ReadText(path));

    private static string ReadText(string path)
    {
        lock (_lock)
            if (_pending.TryGetValue(path, out string? waiting)) return waiting;
        for (int attempt = 1; ; attempt++)
        {
            try
            {
                string text = "";
                if (File.Exists(path))
                {
                    using var s = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
                    using var r = new StreamReader(s, Utf8);
                    text = r.ReadToEnd();
                }
                lock (_lock) _last[path] = text;
                return text;
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                lock (_lock)
                    if (_last.TryGetValue(path, out string? known)) return known;
                if (attempt == 4) throw;
                Thread.Sleep(50);
            }
        }
    }

    /// <summary>Change the file's lines; written shortly after. Never throws.</summary>
    public static void Edit(string path, Action<List<string>> change)
    {
        lock (_editLock)
        try
        {
            lock (_lock)
                if (_stopped) return;
            string before = ReadText(path);
            var lines = SplitLines(before);
            change(lines);
            string after = JoinLines(lines);
            if (after == before && Exists(path)) return;
            lock (_lock)
            {
                if (_stopped) return;
                _pending[path] = after;
                if (!_timerSet) SetTimer(DelayMs);
            }
        }
        catch (Exception ex)
        {
            DebugMonitor.MonitorTextBoxText($" Settings not saved, {Path.GetFileName(path)}: {ex.Message}");
        }
    }

    /// <summary>Replace the whole file now. Throws when it can't be written, so the caller can say so.</summary>
    public static void WriteNow(string path, string text)
    {
        lock (_diskLock)
        {
            lock (_lock)
            {
                if (_stopped) return;
                _pending.Remove(path);
            }
            Replace(path, text);
            lock (_lock) _last[path] = text;
        }
    }

    public static void WriteNow(string path, IEnumerable<string> lines) => WriteNow(path, JoinLines(lines));

    /// <summary>Replace the whole file shortly after. Never throws.</summary>
    public static void Write(string path, IEnumerable<string> lines) =>
        Edit(path, l => { l.Clear(); l.AddRange(lines); });

    /// <summary>Write what is waiting. False when a file could not be written (it stays waiting).</summary>
    public static bool Flush()
    {
        lock (_diskLock)
        {
            KeyValuePair<string, string>[] work;
            lock (_lock)
            {
                _timerSet = false;
                work = _pending.ToArray();
            }
            bool allDone = true;
            foreach (var (path, text) in work)
            {
                string? error = null;
                try { Replace(path, text); }
                catch (Exception ex) { error = ex.Message; }
                bool say;
                lock (_lock)
                {
                    if (error == null)
                    {
                        _last[path] = text;
                        // Edited again while it was being written: the newer text stays waiting.
                        if (_pending.TryGetValue(path, out string? now) && ReferenceEquals(now, text))
                            _pending.Remove(path);
                        say = _failing.Remove(path);
                    }
                    else
                    {
                        allDone = false;
                        say = _failing.Add(path);
                    }
                }
                if (say)
                    DebugMonitor.MonitorTextBoxText(error == null
                        ? $" Settings saved after all: {Path.GetFileName(path)}"
                        : $" Settings not saved yet, {Path.GetFileName(path)}: {error} Trying again.");
            }
            lock (_lock)
                if (_pending.Count > 0 && !_timerSet)
                    SetTimer(allDone ? DelayMs : RetryMs);
            return allDone;
        }
    }

    /// <summary>Reset configuration: drop what is waiting and write nothing more (closing MSCC saves too).</summary>
    public static void StopWrites()
    {
        lock (_diskLock)
        lock (_lock)
        {
            _stopped = true;
            _pending.Clear();
            _last.Clear();
        }
    }

    /// <summary>The reset failed and MSCC goes on: save again.</summary>
    public static void ResumeWrites()
    {
        lock (_lock) _stopped = false;
    }

    private static void SetTimer(int ms)
    {
        _timerSet = true;
        _timer ??= new Timer(_ => Flush());
        _timer.Change(ms, Timeout.Infinite);
    }

    private static void Replace(string path, string text)
    {
        string? dir = Path.GetDirectoryName(path);
        if (!string.IsNullOrEmpty(dir)) Directory.CreateDirectory(dir);
        string tmp = path + ".tmp";
        try
        {
            using (var s = new FileStream(tmp, FileMode.Create, FileAccess.Write, FileShare.None))
            {
                s.Write(Utf8.GetBytes(text));
                s.Flush(flushToDisk: true);
            }
            for (int attempt = 1; ; attempt++)
            {
                try { File.Move(tmp, path, overwrite: true); return; }
                catch (Exception ex) when (attempt < 5 && ex is (IOException or UnauthorizedAccessException))
                {
                    Thread.Sleep(40);   // a server or a scanner has it open for a moment
                }
            }
        }
        catch
        {
            try { File.Delete(tmp); } catch { /* the next save overwrites it */ }
            throw;
        }
    }

    private static List<string> SplitLines(string text)
    {
        var lines = new List<string>();
        using var r = new StringReader(text);
        while (r.ReadLine() is { } line) lines.Add(line);
        return lines;
    }

    private static string JoinLines(IEnumerable<string> lines) =>
        string.Concat(lines.Select(l => l + Environment.NewLine));
}
