<# :
@echo off
rem Double-click: puts all MSCC log files in one zip on the Desktop and says where it is.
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
    try {
        foreach ($f in $files) {
            # ReadWrite + Delete sharing: the servers keep their logs open while they run
            try { $in = New-Object System.IO.FileStream($f.FullName, 'Open', 'Read', 'ReadWrite, Delete') }
            catch { $skipped += $f.Name; continue }
            try {
                $entry = $zip.CreateEntry($f.FullName.Substring($logs.Length + 1).Replace('\', '/'))
                $entry.LastWriteTime = $f.LastWriteTime
                $out = $entry.Open()
                try { $in.CopyTo($out) } finally { $out.Dispose() }
            } finally { $in.Dispose() }
        }
    } finally { $zip.Dispose() }

    $done = $files.Count - $skipped.Count
    if ($done -eq 0) { throw 'None of the log files could be read.' }
    $text = "$done log files saved in:`n`n$zipPath"
    $icon = 'Information'
    if ($skipped.Count) { $text += "`n`nCould not read: " + ($skipped -join ', '); $icon = 'Warning' }
    Show-Message $text $icon
}
catch {
    if ($zipPath) { Remove-Item -LiteralPath $zipPath -ErrorAction SilentlyContinue }
    Show-Message "The log files were not saved.`n`n$($_.Exception.Message)" 'Error'
}
