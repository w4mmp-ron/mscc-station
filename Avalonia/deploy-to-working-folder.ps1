# Copy publish\win-x64-sc into the Avalonia working folder (default C:\mscc-avalonia).
# Does not create a server-less folder and never touches C:\mscc-net9.
# -DryRun prints the plan and writes nothing.

param(
    [string]$Target = "C:\mscc-avalonia",
    [string]$Source = "",
    [string]$ServerSource = "",
    [switch]$DryRun,
    [switch]$NoShortcut
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $Root

# String check only. Must run before any Test-Path, listing, or process query of the target.
$targetFull = [System.IO.Path]::GetFullPath($Target).TrimEnd('\')
$banned = [System.IO.Path]::GetFullPath("C:\mscc-net9").TrimEnd('\')
if ($targetFull.Equals($banned, [StringComparison]::OrdinalIgnoreCase) -or
    $targetFull.StartsWith($banned + "\", [StringComparison]::OrdinalIgnoreCase)) {
    throw "Refusing target ${targetFull}: it is C:\mscc-net9 or under it."
}

function Assert-NotNet9([string]$path) {
    $full = [System.IO.Path]::GetFullPath($path).TrimEnd('\')
    if ($full.Equals($banned, [StringComparison]::OrdinalIgnoreCase) -or
        $full.StartsWith($banned + "\", [StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to touch C:\mscc-net9 ($full)."
    }
}

if ([string]::IsNullOrWhiteSpace($Source)) {
    $Source = Join-Path $Root "publish\win-x64-sc"
}
$sourceFull = [System.IO.Path]::GetFullPath($Source).TrimEnd('\')

$serverExes = @("Mscc-trans.exe", "mscc-recv.exe", "ms-sdr-MKII.exe")
if (-not (Test-Path -LiteralPath $targetFull)) {
    throw "Refusing: target folder is missing ($targetFull). This script does not create a server-less folder."
}
foreach ($server in $serverExes) {
    if (-not (Test-Path -LiteralPath (Join-Path $targetFull $server))) {
        throw "Refusing: target is missing $server ($targetFull)."
    }
}

if ([string]::IsNullOrWhiteSpace($ServerSource)) {
    $ServerSource = Join-Path (Split-Path -Parent $Root) "mscc-ui\Release\windows-avalonia"
}
$serverSourceFull = [System.IO.Path]::GetFullPath($ServerSource).TrimEnd('\')
Assert-NotNet9 $serverSourceFull

$serverFiles = @(
    "ms-sdr-MKII.exe",
    "mscc-recv.exe",
    "Mscc-trans.exe",
    "libusb-1.0.dll",
    "portaudio_x86.dll",
    "pthreadVC2.dll"
)
foreach ($name in $serverFiles) {
    $serverPath = Join-Path $serverSourceFull $name
    if (-not (Test-Path -LiteralPath $serverPath)) {
        throw "Refusing: server source is missing $name ($serverSourceFull)."
    }
}

function Test-AvaloniaServerExe([string]$path) {
    $bytes = [System.IO.File]::ReadAllBytes($path)
    $ascii = [System.Text.Encoding]::ASCII.GetString($bytes)
    $leaf = [System.IO.Path]::GetFileName($path)
    if ($ascii.IndexOf("MSCC-Avalonia/server", [StringComparison]::Ordinal) -lt 0) {
        throw "Refusing: $leaf does not contain MSCC-Avalonia/server ($path)."
    }
    if ($ascii.IndexOf("MSCC-NET9", [StringComparison]::OrdinalIgnoreCase) -ge 0) {
        throw "Refusing: $leaf contains MSCC-NET9 ($path)."
    }
}

foreach ($exe in $serverExes) {
    Test-AvaloniaServerExe (Join-Path $serverSourceFull $exe)
}

$hostDir = Join-Path $Root "windows-host"
$hostNames = @(
    "Start-MsccServers.bat",
    "runhidden.vbs",
    "Install-MsccServers-AtBoot.bat",
    "Start-MsccServers-README.txt"
)
foreach ($name in $hostNames) {
    $hostPath = Join-Path $hostDir $name
    if (-not (Test-Path -LiteralPath $hostPath)) {
        throw "Refusing: windows-host is missing $name ($hostDir)."
    }
}
$importScript = Join-Path $Root "Import-FromMsccNet9.ps1"
if (-not (Test-Path -LiteralPath $importScript)) {
    throw "Refusing: Import-FromMsccNet9.ps1 is missing beside this script."
}

$avaloniaExe = Join-Path $sourceFull "MSCC.Avalonia.exe"
$avaloniaDll = Join-Path $sourceFull "MSCC.Avalonia.dll"
if (-not (Test-Path -LiteralPath $avaloniaExe)) {
    throw "Refusing: source has no MSCC.Avalonia.exe ($sourceFull)."
}
if (-not (Test-Path -LiteralPath $avaloniaDll)) {
    throw "publish is stale: run publish-for-windows.ps1"
}

$srcTree = Join-Path $Root "src"
$newestUtc = [datetime]::MinValue
$newestName = ""
Get-ChildItem -LiteralPath $srcTree -Recurse -File | ForEach-Object {
    $ext = $_.Extension.ToLowerInvariant()
    if ($ext -ne ".cs" -and $ext -ne ".axaml" -and $ext -ne ".csproj") { return }
    if ($_.FullName -match '\\(bin|obj)\\') { return }
    if ($_.LastWriteTimeUtc -gt $newestUtc) {
        $newestUtc = $_.LastWriteTimeUtc
        $newestName = $_.FullName
    }
}
$dllUtc = (Get-Item -LiteralPath $avaloniaDll).LastWriteTimeUtc
if ($dllUtc -lt $newestUtc) {
    throw "publish is stale: run publish-for-windows.ps1 ($([System.IO.Path]::GetFileName($newestName)) is newer than MSCC.Avalonia.dll)"
}

$targetPrefix = $targetFull + "\"
Get-CimInstance Win32_Process | ForEach-Object {
    $exePath = $_.ExecutablePath
    if ([string]::IsNullOrWhiteSpace($exePath)) { return }
    $fullExe = [System.IO.Path]::GetFullPath($exePath)
    if ($fullExe.StartsWith($targetPrefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing: $($_.Name) (pid $($_.ProcessId)) is running from $targetFull. Close it. This script does not kill it."
    }
}

# Names the working folder must keep. A publish that contains one of them is refused
# so the copy cannot overwrite a server, init-files, factory, or firmware folder.
$protectedFiles = @(
    "power.ini",
    "power_cal-restore-NEW-HP.ini"
)
$protectedDirs = @(
    "init-files",
    "factory",
    "Black Pill Firmware",
    "Keyer Firmware",
    "PSoC Firmware",
    "utilities"
)

function Test-ProtectedName([string]$name, [bool]$isDirectory) {
    if ($isDirectory) {
        foreach ($dir in $protectedDirs) {
            if ($name.Equals($dir, [StringComparison]::OrdinalIgnoreCase)) { return $true }
        }
        return $false
    }
    foreach ($file in $protectedFiles) {
        if ($name.Equals($file, [StringComparison]::OrdinalIgnoreCase)) { return $true }
    }
    return $false
}

Get-ChildItem -LiteralPath $sourceFull -Recurse -Force | ForEach-Object {
    if (Test-ProtectedName $_.Name $_.PSIsContainer) {
        throw "Refusing: source contains protected name '$($_.Name)' ($($_.FullName))."
    }
}

$sourceHasRuntimes = Test-Path -LiteralPath (Join-Path $sourceFull "runtimes")
$sourceHasPorts = Test-Path -LiteralPath (Join-Path $sourceFull "System.IO.Ports.dll")
$removeRuntimes = $false
if (-not $sourceHasRuntimes) {
    if (-not $sourceHasPorts) {
        throw "Refusing to remove runtimes\: source has no runtimes\ and no System.IO.Ports.dll in the root."
    }
    $removeRuntimes = $true
}

$explicitNames = @(
    "MSCC.Wpf.exe",
    "MSCC.Wpf.dll",
    "MSCC.Wpf.deps.json",
    "MSCC.Wpf.runtimeconfig.json",
    "NAudio.dll",
    "NAudio.Asio.dll",
    "NAudio.Midi.dll",
    "NAudio.Wasapi.dll",
    "NAudio.WinForms.dll",
    "MsccRemotePhones.exe",
    "MsccRemotePhones.dll",
    "MsccRemotePhones.deps.json",
    "MsccRemotePhones.runtimeconfig.json",
    "MsccRemotePhones.pdb",
    "Uninstall.exe",
    "Uninstall.ini",
    "MSCC-Remote.exe",
    "MSCC-Remote.dll",
    "MSCC-Remote.deps.json",
    "MSCC-Remote.runtimeconfig.json",
    "MSCC-Remote.pdb",
    "mscc-remote.ico",
    "mscc-init.exe",
    "Initialize.bat",
    "EXTERNAL-KEYER-LOCAL-REMOTE.md"
)

$removePaths = New-Object System.Collections.Generic.List[string]
function Add-Removal([string]$path) {
    if (-not (Test-Path -LiteralPath $path)) { return }
    $full = [System.IO.Path]::GetFullPath($path)
    foreach ($have in $removePaths) {
        if ($have.Equals($full, [StringComparison]::OrdinalIgnoreCase)) { return }
    }
    $removePaths.Add($full)
}

foreach ($name in $explicitNames) {
    Add-Removal (Join-Path $targetFull $name)
}
Get-ChildItem -LiteralPath $targetFull -File -Force | ForEach-Object {
    if ($_.Extension -eq ".pdb" -or $_.Name -like "*-backup.exe") {
        Add-Removal $_.FullName
    }
}
Add-Removal (Join-Path $targetFull "utilities\vcredist_x64.exe")
Add-Removal (Join-Path $targetFull "utilities\vc_redist.x64.exe")
if ($removeRuntimes) {
    Add-Removal (Join-Path $targetFull "runtimes")
}

foreach ($path in $removePaths) {
    Assert-NotNet9 $path
    $leaf = Split-Path -Leaf $path
    $isDir = (Test-Path -LiteralPath $path -PathType Container)
    if (Test-ProtectedName $leaf $isDir) {
        throw "Refusing: removal list includes protected name '$leaf'."
    }
}

function Get-TreeBytes([string]$path) {
    if (-not (Test-Path -LiteralPath $path)) { return [int64]0 }
    $item = Get-Item -LiteralPath $path -Force
    if (-not $item.PSIsContainer) { return [int64]$item.Length }
    $sum = [int64]0
    Get-ChildItem -LiteralPath $path -Recurse -File -Force | ForEach-Object { $sum += $_.Length }
    return $sum
}

$bytesFreed = [int64]0
$removedShown = New-Object System.Collections.Generic.List[string]
foreach ($path in $removePaths) {
    Assert-NotNet9 $path
    $bytesFreed += Get-TreeBytes $path
    $rel = $path.Substring($targetFull.Length).TrimStart('\')
    if ((Get-Item -LiteralPath $path -Force).PSIsContainer) { $rel = $rel.TrimEnd('\') + "\" }
    $removedShown.Add($rel)
    if ($DryRun) {
        Write-Host "Would remove: $rel"
    } else {
        Remove-Item -LiteralPath $path -Recurse -Force
        Write-Host "Removed: $rel"
    }
}

if ($removeRuntimes) {
    Write-Host "runtimes removed: source has no runtimes folder and System.IO.Ports.dll is in the source root."
} elseif ($sourceHasRuntimes) {
    Write-Host "runtimes kept: source has a runtimes folder."
}

$firewallScript = Join-Path $Root "Add-MsccFirewall.ps1"
if (-not (Test-Path -LiteralPath $firewallScript)) {
    throw "Refusing: Add-MsccFirewall.ps1 is missing beside this script."
}

$copied = 0
Get-ChildItem -LiteralPath $sourceFull -Recurse -File -Force | ForEach-Object {
    if ($_.Extension -eq ".pdb") { return }
    $rel = $_.FullName.Substring($sourceFull.Length).TrimStart('\')
    $dest = Join-Path $targetFull $rel
    Assert-NotNet9 $dest
    if (-not $DryRun) {
        $destDir = Split-Path -Parent $dest
        if (-not (Test-Path -LiteralPath $destDir)) {
            New-Item -ItemType Directory -Path $destDir -Force | Out-Null
        }
        Copy-Item -LiteralPath $_.FullName -Destination $dest -Force
    }
    $script:copied++
}

$firewallDest = Join-Path $targetFull "Add-MsccFirewall.ps1"
Assert-NotNet9 $firewallDest
if ($DryRun) {
    Write-Host "Would copy: Add-MsccFirewall.ps1"
} else {
    Copy-Item -LiteralPath $firewallScript -Destination $firewallDest -Force
    Write-Host "Copied: Add-MsccFirewall.ps1"
}
$copied++

$extraCopies = New-Object System.Collections.Generic.List[object]
function Add-RootCopy([string]$srcPath, [string]$destName) {
    $dest = Join-Path $targetFull $destName
    Assert-NotNet9 $dest
    if ($DryRun) {
        Write-Host "Would copy: $destName"
    } else {
        Copy-Item -LiteralPath $srcPath -Destination $dest -Force
        Write-Host "Copied: $destName"
    }
    $script:copied++
    $script:extraCopies.Add([pscustomobject]@{ Src = $srcPath; Dest = $dest; Name = $destName })
}

foreach ($name in $serverFiles) {
    Add-RootCopy (Join-Path $serverSourceFull $name) $name
}
foreach ($name in $hostNames) {
    Add-RootCopy (Join-Path $hostDir $name) $name
}
Add-RootCopy $importScript "Import-FromMsccNet9.ps1"

$desktop = [Environment]::GetFolderPath("Desktop")
$shortcut = Join-Path $desktop "MSCC Avalonia.lnk"
$deployedExe = Join-Path $targetFull "MSCC.Avalonia.exe"
if ($NoShortcut) {
    Write-Host "Shortcut: skipped (-NoShortcut)."
} elseif ($DryRun) {
    Write-Host "Would create or update shortcut: $shortcut -> $deployedExe (working directory $targetFull)"
} else {
    $shell = New-Object -ComObject WScript.Shell
    $link = $shell.CreateShortcut($shortcut)
    $link.TargetPath = $deployedExe
    $link.WorkingDirectory = $targetFull
    $link.Save()
    Write-Host "Shortcut: $shortcut -> $deployedExe"
}

$targetBytes = Get-TreeBytes $targetFull
if ($DryRun) {
    # Projected size: current tree, minus removals, plus files the copy would add or grow.
    $projected = $targetBytes - $bytesFreed
    Get-ChildItem -LiteralPath $sourceFull -Recurse -File -Force | ForEach-Object {
        if ($_.Extension -eq ".pdb") { return }
        $rel = $_.FullName.Substring($sourceFull.Length).TrimStart('\')
        $dest = Join-Path $targetFull $rel
        $old = [int64]0
        if (Test-Path -LiteralPath $dest) { $old = (Get-Item -LiteralPath $dest -Force).Length }
        $script:projected += ($_.Length - $old)
    }
    $fwOld = [int64]0
    if (Test-Path -LiteralPath $firewallDest) { $fwOld = (Get-Item -LiteralPath $firewallDest -Force).Length }
    $projected += ((Get-Item -LiteralPath $firewallScript).Length - $fwOld)
    foreach ($extra in $extraCopies) {
        $old = [int64]0
        if (Test-Path -LiteralPath $extra.Dest) { $old = (Get-Item -LiteralPath $extra.Dest -Force).Length }
        $script:projected += ((Get-Item -LiteralPath $extra.Src).Length - $old)
    }
    $targetBytes = $projected
    $versionExe = $avaloniaExe
} else {
    $versionExe = $deployedExe
}

$info = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($versionExe)
$stamp = (Get-Item -LiteralPath $versionExe).LastWriteTime.ToString("yyyy-MM-dd HH:mm:ss")

Write-Host ""
Write-Host $(if ($DryRun) { "Dry run summary" } else { "Deploy summary" })
Write-Host "Files copied: $copied"
Write-Host "Files removed: $($removedShown.Count)"
Write-Host "Bytes freed: $bytesFreed"
Write-Host "Target size: $targetBytes"
Write-Host "Exe version: $($info.FileVersion)"
Write-Host "Exe timestamp: $stamp"
Write-Host "Server exe versions:"
foreach ($exe in $serverExes) {
    $verPath = if ($DryRun) { Join-Path $serverSourceFull $exe } else { Join-Path $targetFull $exe }
    $serverInfo = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($verPath)
    $verText = $serverInfo.FileVersion
    if ([string]::IsNullOrWhiteSpace($verText)) { $verText = "(no VERSIONINFO resource)" }
    $verLen = (Get-Item -LiteralPath $verPath).Length
    Write-Host "  $exe $verText ($verLen bytes)"
}
Write-Host "Host scripts copied: $($hostNames -join ', ')"
Write-Host "Target: $targetFull"
