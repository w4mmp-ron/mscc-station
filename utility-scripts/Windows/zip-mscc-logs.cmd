<# :
@echo off
rem Double-click: puts all MSCC log files in one zip on the Desktop and says where it is.
rem In the zip only, private details are replaced: user name, computer names, network addresses, your
rem callsign, grid and CQ texts. The log files on this PC are not changed.
set "ZIP_LOGS_SELF=%~f0"
powershell -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -Command "Invoke-Expression (Get-Content -LiteralPath $env:ZIP_LOGS_SELF -Raw)"
exit /b
#>
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms, System.IO.Compression, System.IO.Compression.FileSystem

function Show-Message($text, $icon) {
    $top = New-Object System.Windows.Forms.Form -Property @{ TopMost = $true }   # keeps the message in front
    [void][System.Windows.Forms.MessageBox]::Show($top, $text, 'MSCC log files', 'OK', $icon)
    $top.Dispose()
}

# Words that are also program or radio names: replacing them would make the logs useless.
$keepWords = 'proficio', 'geminus', 'ultimus', 'multus', 'mscc', 'localhost', 'radio', 'server', 'client', 'user', 'users',
             'public', 'audio', 'windows', 'admin', 'error', 'local', 'remote', 'phones', 'digital', 'main', 'host', 'test'

# What is known about this PC: a list of name / label pairs, longest name first.
function Get-PrivateNames($settings, $userName, $profileDir, $computerName) {
    $list = @()
    foreach ($n in $userName, (Split-Path -Leaf $profileDir)) { $list += , @($n, 'USER') }
    $list += , @($computerName, 'COMPUTER')
    if (Test-Path -LiteralPath $settings) {
        $hosts = 0
        foreach ($line in [System.IO.File]::ReadAllLines($settings)) {
            if ($line -match '^\s*FDVR_CALLSIGN\s*=\s*([^;]+)') { $list += , @($Matches[1].Trim(), 'MYCALL') }
            elseif ($line -match '^\s*FDVR_GRID\s*=\s*([^;]+)') { $list += , @($Matches[1].Trim(), 'MYGRID') }
            elseif ($line -match '^\s*HOST_RECENT\s*=\s*([^;]+)') {
                foreach ($h in $Matches[1].Split(',')) {
                    $h = $h.Trim()
                    if ($h -match '[A-Za-z]' -and $h -ne $computerName -and $keepWords -notcontains $h) { $hosts++; $list += , @($h, "HOST-$hosts") }
                }
            }
        }
    }
    $seen = @{}; $names = @()
    foreach ($e in $list) {
        if (-not $e[0] -or $e[0].Length -lt 2 -or $keepWords -contains $e[0] -or $seen[$e[0]]) { continue }
        $seen[$e[0]] = 1
        $names += , $e
        # the logs are read byte for byte: a name with accents looks different in a UTF-8 and in an ANSI log
        if ($e[0] -match '[^\x00-\x7F]') {
            foreach ($enc in [Text.Encoding]::UTF8, [Text.Encoding]::Default) { $names += , @($latin1.GetString($enc.GetBytes($e[0])), $e[1]) }
        }
    }
    , @($names | Sort-Object { $_[0].Length } -Descending)
}

# One log text without private details. $addresses keeps the labels: one address has the same label in all files.
function Clear-Private($text, $names, $addresses) {
    # any user's folder in a path, then the known names wherever they stand
    $text = [regex]::Replace($text, '(?i)([\\/]+(?:Users|home)[\\/]+)(?!Public[\\/])[^\\/:*?"<>|\r\n]+(?=[\\/])', '${1}USER')
    foreach ($n in $names) {
        $text = [regex]::Replace($text, '(?i)(?<![A-Za-z0-9_])' + [regex]::Escape($n[0]) + '(?![A-Za-z0-9_])', $n[1])
    }
    $text = [regex]::Replace($text, '[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)*\.[A-Za-z]{2,}', 'EMAIL')
    # CQ memory texts: the whole text, and the same text letter by letter
    $text = [regex]::Replace($text, '(?m)(Keyer memory store slot \d+ \(\d+ chars\): ).*?(\r?)$', '${1}(text removed)${2}')
    $text = [regex]::Replace($text, "(KEYER_MEM 0x9C )'.'", "`${1}'*'")
    $text = [regex]::Replace($text, '(\(CMD_SET_KEYER_MEMORY\) len=\d+ payload=)(?:[2-6][0-9A-F]|7[0-9A-E])', '${1}XX')
    $text = [regex]::Replace($text, '(\(CMD_SET_REMOTE_RX_HOST\) len=\d+ payload=)[0-9A-F-]+', '${1}XX')
    # network addresses; not version numbers, and not the ones that are the same on every PC
    $label = [System.Text.RegularExpressions.MatchEvaluator] {
        param($m)
        $ip = $null
        if (-not [System.Net.IPAddress]::TryParse($m.Value, [ref]$ip)) { return $m.Value }
        $a = $ip.ToString()
        if ($a -match '^(127\.|0\.0\.0\.0$|255\.255\.255\.255$|::1?$)') { return $m.Value }
        if (-not $addresses.ContainsKey($a)) { $addresses[$a] = 'ADDRESS-' + ($addresses.Count + 1) }
        $addresses[$a]
    }
    $text = [regex]::Replace($text, '(?i)(?<![\w.])(?<!version[ =:]{0,3})(?:\d{1,3}\.){3}\d{1,3}(?![\w]|\.\d)', $label)
    [regex]::Replace($text, '(?i)(?<![\w:.])(?=[0-9a-f:]*[0-9][0-9a-f:]*)(?:[0-9a-f]{1,4}:){1,7}(?::[0-9a-f]{1,4}|[0-9a-f]{1,4}|:)(?::[0-9a-f]{1,4}){0,6}(?![\w:])', $label)
}

$latin1 = [Text.Encoding]::GetEncoding(28591)    # one byte = one character, so nothing else in a log changes
$zipPath = $null
try {
    $logs = Join-Path $env:LOCALAPPDATA 'MSCC-NET9\logs'
    $files = @()
    if (Test-Path -LiteralPath $logs) { $files = @(Get-ChildItem -LiteralPath $logs -Recurse -File) }
    if ($files.Count -eq 0) {
        Show-Message "No MSCC log files found in:`n`n$logs" 'Warning'
        exit
    }

    $desktop = [Environment]::GetFolderPath('Desktop')
    $target  = Join-Path $desktop ('MSCC-logs-{0:yyyy-MM-dd-HHmmss}.zip' -f (Get-Date))
    $zip = [System.IO.Compression.ZipFile]::Open($target, 'Create')
    $zipPath = $target
    $skipped = @()
    $addresses = @{}
    $names = Get-PrivateNames (Join-Path $env:LOCALAPPDATA 'MSCC-NET9\MSCC_Client.ini') $env:USERNAME $env:USERPROFILE $env:COMPUTERNAME
    try {
        foreach ($f in $files) {
            # ReadWrite + Delete sharing: the servers keep their logs open while they run
            try { $in = New-Object System.IO.FileStream($f.FullName, 'Open', 'Read', 'ReadWrite, Delete') }
            catch { $skipped += $f.Name; continue }
            try {
                $raw = New-Object System.IO.MemoryStream
                $in.CopyTo($raw)
                # only plain text can be cleaned: anything else (a memory dump, a recording) stays out of the zip
                if ($raw.Length -gt 200MB) { $skipped += $f.Name; continue }
                $bytes = $raw.ToArray()
                if ([Array]::IndexOf($bytes, [byte]0) -ge 0) { $skipped += $f.Name; continue }
                try { $clean = $latin1.GetBytes((Clear-Private $latin1.GetString($bytes) $names $addresses)) }
                catch { $skipped += $f.Name; continue }
                $entry = $zip.CreateEntry($f.FullName.Substring($logs.Length + 1).Replace('\', '/'))
                $entry.LastWriteTime = $f.LastWriteTime
                $out = $entry.Open()
                try { $out.Write($clean, 0, $clean.Length) } finally { $out.Dispose() }
            } finally { $in.Dispose() }
        }
    } finally { $zip.Dispose() }

    $done = $files.Count - $skipped.Count
    if ($done -eq 0) { throw 'None of the log files could be read or cleaned.' }
    $text = "$done log files saved in:`n`n$zipPath"
    $text += "`n`nYour user name, computer name, network addresses, callsign and CQ texts were replaced in the zip."
    $icon = 'Information'
    if ($skipped.Count) { $text += "`n`nLeft out (could not be read or cleaned): " + ($skipped -join ', '); $icon = 'Warning' }
    Show-Message $text $icon
}
catch {
    if ($zipPath) { Remove-Item -LiteralPath $zipPath -ErrorAction SilentlyContinue }
    Show-Message "The log files were not saved.`n`n$($_.Exception.Message)" 'Error'
}
