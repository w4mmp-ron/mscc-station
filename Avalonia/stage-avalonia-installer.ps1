# Stage the MSCC Avalonia Actual Installer payload into Avalonia\installer-stage.
# Wipes and rebuilds only that folder. Never touches C:\mscc-avalonia or C:\mscc-net9.
# -DryRun prints the plan and writes nothing.

[CmdletBinding()]
param(
    [string]$OutDir = "",
    [switch]$SyncAip,
    [switch]$DryRun
)

$ErrorActionPreference = "Stop"
$Avalonia = Split-Path -Parent $MyInvocation.MyCommand.Path
$Repo = Split-Path -Parent $Avalonia
Set-Location $Avalonia

if ([string]::IsNullOrWhiteSpace($OutDir)) {
    $OutDir = Join-Path $Avalonia "installer-stage"
}

function Normalize-Dir([string]$path) {
    return [System.IO.Path]::GetFullPath($path).TrimEnd('\')
}

$outFull = Normalize-Dir $OutDir
$avaloniaFull = Normalize-Dir $Avalonia
$bannedRoots = @(
    (Normalize-Dir "C:\mscc-avalonia"),
    (Normalize-Dir "C:\mscc-net9")
)
foreach ($banned in $bannedRoots) {
    if ($outFull.Equals($banned, [StringComparison]::OrdinalIgnoreCase) -or
        $outFull.StartsWith($banned + "\", [StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing: OutDir is $banned or under it ($outFull)."
    }
}
if ([System.IO.Path]::GetFileName($outFull) -ne "installer-stage") {
    throw "Refusing: OutDir leaf must be installer-stage ($outFull)."
}
if (-not $outFull.StartsWith($avaloniaFull + "\", [StringComparison]::OrdinalIgnoreCase)) {
    throw "Refusing: OutDir must be inside $avaloniaFull ($outFull)."
}

function Test-ForbiddenName([string]$name) {
    if ($name -eq "bin" -or $name -eq "obj") { return $true }
    if ($name -like "*.pdb" -or $name -like "*.tlog") { return $true }
    if ($name -eq "mscc-init.exe") { return $true }
    if ($name -eq "Initialize.bat") { return $true }
    if ($name -like "MSCC-Remote.*") { return $true }
    if ($name -eq "mscc-remote.ico") { return $true }
    if ($name -like "MSCC.Wpf.*") { return $true }
    if ($name -like "MsccRemotePhones.*") { return $true }
    if ($name -eq "EXTERNAL-KEYER-LOCAL-REMOTE.md") { return $true }
    if ($name -like "*.ps1") { return $true }
    if ($name -eq "Import-FromMsccNet9.ps1") { return $true }
    if ($name -eq "Add-MsccFirewall.ps1") { return $true }
    if ($name -eq "vcredist_x86.exe") { return $true }
    if ($name -eq "vcredist_x64.exe") { return $true }
    if ($name -eq "vc_redist.x86.exe") { return $true }
    if ($name -eq "vc_redist.x64.exe") { return $true }
    if ($name -like "Uninstall.*") { return $true }
    return $false
}

function Test-RootOnlyForbidden([string]$rel) {
    $leaf = [System.IO.Path]::GetFileName($rel)
    if ($leaf -ne "power.ini" -and $leaf -ne "power_cal-restore-NEW-HP.ini") { return $false }
    return -not ($rel.Contains("\") -or $rel.Contains("/"))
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

$publishExe = Join-Path $Avalonia "publish\win-x64-sc\MSCC.Avalonia.exe"
if (-not (Test-Path -LiteralPath $publishExe)) {
    throw "publish is stale: run publish-for-windows.ps1 (MSCC.Avalonia.exe is missing)."
}
$srcTree = Join-Path $Avalonia "src"
$newestUtc = [datetime]::MinValue
$newestName = ""
Get-ChildItem -LiteralPath $srcTree -Recurse -File -Force | ForEach-Object {
    $ext = $_.Extension.ToLowerInvariant()
    if ($ext -ne ".cs" -and $ext -ne ".axaml" -and $ext -ne ".csproj") { return }
    if ($_.FullName -match '\\(bin|obj)\\') { return }
    if ($_.LastWriteTimeUtc -gt $newestUtc) {
        $newestUtc = $_.LastWriteTimeUtc
        $newestName = $_.FullName
    }
}
$exeUtc = (Get-Item -LiteralPath $publishExe).LastWriteTimeUtc
if ($exeUtc -lt $newestUtc) {
    $leaf = [System.IO.Path]::GetFileName($newestName)
    throw "publish is stale: run publish-for-windows.ps1 ($leaf is newer than MSCC.Avalonia.exe)."
}

$serverSource = Join-Path $Repo "mscc-ui\Release\windows-avalonia"
$serverFiles = @(
    "ms-sdr-MKII.exe",
    "mscc-recv.exe",
    "Mscc-trans.exe",
    "libusb-1.0.dll",
    "portaudio_x86.dll",
    "pthreadVC2.dll",
    "msvcr100.dll",
    "vcruntime140.dll"
)
$serverExes = @("ms-sdr-MKII.exe", "mscc-recv.exe", "Mscc-trans.exe")
foreach ($name in $serverFiles) {
    $serverPath = Join-Path $serverSource $name
    if (-not (Test-Path -LiteralPath $serverPath)) {
        throw "Refusing: server source is missing $name ($serverSource)."
    }
}
foreach ($name in $serverExes) {
    Test-AvaloniaServerExe (Join-Path $serverSource $name)
}

$payload = Join-Path $Repo "mscc-ui\installer\windows\payload"
$payloadFolders = @(
    "init-files",
    "PSoC Firmware",
    "Black Pill Firmware",
    "Keyer Firmware",
    "utilities"
)
foreach ($folder in $payloadFolders) {
    $folderPath = Join-Path $payload $folder
    if (-not (Test-Path -LiteralPath $folderPath -PathType Container)) {
        throw "Refusing: WPF payload folder is missing $folder ($payload)."
    }
}
$factory = Join-Path $Repo "factory"
if (-not (Test-Path -LiteralPath $factory -PathType Container)) {
    throw "Refusing: repo factory folder is missing ($factory)."
}

$hostDir = Join-Path $Avalonia "windows-host"
$hostNames = @(
    "Start-MsccServers.bat",
    "runhidden.vbs",
    "Install-MsccServers-AtBoot.bat",
    "Start-MsccServers-README.txt"
)
foreach ($name in $hostNames) {
    if (-not (Test-Path -LiteralPath (Join-Path $hostDir $name))) {
        throw "Refusing: windows-host is missing $name ($hostDir)."
    }
}
$iconSrc = Join-Path $Avalonia "src\MSCC.Avalonia\Assets\mscc-avalonia.ico"
if (-not (Test-Path -LiteralPath $iconSrc)) {
    throw "Refusing: mscc-avalonia.ico is missing ($iconSrc)."
}

$batSrc = Join-Path $hostDir "Start-MsccServers.bat"
$batText = [System.IO.File]::ReadAllText($batSrc)
if ($batText -match "MSCC-NET9") {
    throw "Audit failed: Start-MsccServers.bat contains MSCC-NET9."
}

if (Test-Path -LiteralPath $outFull) {
    $prefix = $outFull + "\"
    Get-CimInstance Win32_Process | ForEach-Object {
        $exePath = $_.ExecutablePath
        if ([string]::IsNullOrWhiteSpace($exePath)) { return }
        $fullExe = [System.IO.Path]::GetFullPath($exePath)
        if ($fullExe.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase)) {
            throw "Refusing: $($_.Name) (pid $($_.ProcessId)) is running from $outFull. Close it. This script does not kill it."
        }
    }
}

$script:plan = @{}
$script:skipped = New-Object System.Collections.Generic.List[string]
$script:bytes = [int64]0

function Add-Planned([string]$src, [string]$rel) {
    $rel = ($rel -replace "/", "\").TrimStart("\")
    $parts = $rel -split "\\"
    foreach ($part in $parts) {
        if (Test-ForbiddenName $part) {
            $script:skipped.Add($rel)
            return
        }
    }
    if (Test-RootOnlyForbidden $rel) {
        $script:skipped.Add($rel)
        return
    }
    $len = [int64](Get-Item -LiteralPath $src).Length
    if ($script:plan.ContainsKey($rel)) {
        $script:bytes -= [int64]$script:plan[$rel].Length
    }
    $script:plan[$rel] = [pscustomobject]@{ Src = $src; Length = $len }
    $script:bytes += $len
}

function Add-Tree([string]$srcRoot, [string]$destRel) {
    $rootFull = Normalize-Dir $srcRoot
    Get-ChildItem -LiteralPath $rootFull -Recurse -File -Force | ForEach-Object {
        $rel = $_.FullName.Substring($rootFull.Length).TrimStart("\")
        if ($destRel -eq "factory" -and $_.Name -eq "README.md" -and $rel -eq "README.md") {
            $script:skipped.Add("factory\README.md")
            return
        }
        if ([string]::IsNullOrWhiteSpace($destRel)) {
            Add-Planned $_.FullName $rel
        } else {
            Add-Planned $_.FullName (Join-Path $destRel $rel)
        }
    }
}

$publishRoot = Join-Path $Avalonia "publish\win-x64-sc"
Add-Tree $publishRoot ""
foreach ($name in $serverFiles) {
    Add-Planned (Join-Path $serverSource $name) $name
}
foreach ($name in $hostNames) {
    Add-Planned (Join-Path $hostDir $name) $name
}
Add-Planned $iconSrc "mscc-avalonia.ico"
foreach ($folder in $payloadFolders) {
    Add-Tree (Join-Path $payload $folder) $folder
}
Add-Tree $factory "factory"

foreach ($rel in @($script:plan.Keys)) {
    if ($rel -like "*.ps1") {
        throw "Audit failed: plan contains a PowerShell script ($rel)."
    }
    if ($rel -eq "factory\README.md") {
        throw "Audit failed: plan contains factory\README.md."
    }
    $leaf = [System.IO.Path]::GetFileName($rel)
    if (Test-ForbiddenName $leaf) {
        throw "Audit failed: plan contains forbidden name $rel."
    }
    if (Test-RootOnlyForbidden $rel) {
        throw "Audit failed: plan contains forbidden root name $rel."
    }
    if ($rel -like "*.pdb") {
        throw "Audit failed: plan contains a pdb ($rel)."
    }
}
foreach ($name in $serverExes) {
    if (-not $script:plan.ContainsKey($name)) {
        throw "Audit failed: plan is missing $name."
    }
    Test-AvaloniaServerExe $script:plan[$name].Src
}
foreach ($name in @("msvcr100.dll", "vcruntime140.dll")) {
    if (-not $script:plan.ContainsKey($name)) {
        throw "Audit failed: plan is missing $name."
    }
}

$warnExt = @(".txt", ".md", ".rtf", ".bat", ".vbs", ".ini")
foreach ($rel in ($script:plan.Keys | Sort-Object)) {
    $ext = [System.IO.Path]::GetExtension($rel).ToLowerInvariant()
    if ($warnExt -notcontains $ext) { continue }
    $body = [System.IO.File]::ReadAllText($script:plan[$rel].Src)
    if ($body -match "WPF|MSCC-NET9|mscc-net9|MSCC\.Wpf|MSCC-Remote") {
        Write-Host "Warning: $rel matches WPF|MSCC-NET9|mscc-net9|MSCC.Wpf|MSCC-Remote."
    }
}

if ($DryRun) {
    Write-Host "Would wipe and rebuild: $outFull"
} else {
    if ([System.IO.Path]::GetFileName($outFull) -ne "installer-stage") {
        throw "Refusing: wipe leaf is not installer-stage."
    }
    if (Test-Path -LiteralPath $outFull) {
        Remove-Item -LiteralPath $outFull -Recurse -Force
    }
    New-Item -ItemType Directory -Path $outFull | Out-Null
    foreach ($rel in $script:plan.Keys) {
        $dest = Join-Path $outFull $rel
        $destDir = Split-Path -Parent $dest
        if (-not (Test-Path -LiteralPath $destDir)) {
            New-Item -ItemType Directory -Path $destDir -Force | Out-Null
        }
        Copy-Item -LiteralPath $script:plan[$rel].Src -Destination $dest -Force
    }
    Get-ChildItem -LiteralPath $outFull -Recurse -Force | ForEach-Object {
        $rel = $_.FullName.Substring($outFull.Length).TrimStart("\")
        if (Test-ForbiddenName $_.Name) {
            throw "Audit failed: forbidden name $($_.FullName)."
        }
        if (-not $_.PSIsContainer -and (Test-RootOnlyForbidden $rel)) {
            throw "Audit failed: forbidden root name $($_.FullName)."
        }
    }
    $stagedBat = Join-Path $outFull "Start-MsccServers.bat"
    $stagedBatText = [System.IO.File]::ReadAllText($stagedBat)
    if ($stagedBatText -match "MSCC-NET9") {
        throw "Audit failed: staged Start-MsccServers.bat contains MSCC-NET9."
    }
    foreach ($name in $serverExes) {
        Test-AvaloniaServerExe (Join-Path $outFull $name)
    }
}

$csprojPath = Join-Path $Avalonia "src\MSCC.Avalonia\MSCC.Avalonia.csproj"
$csprojText = [System.IO.File]::ReadAllText($csprojPath)
if ($csprojText -notmatch "<Version>([^<]+)</Version>") {
    throw "Refusing: MSCC.Avalonia.csproj has no Version."
}
$version = $Matches[1].Trim()
$expectedSetup = "mscc-avalonia-$version-install"
$aipPath = Join-Path $Repo "Avalonia.aip"

function Read-AipValue([string]$text, [string]$key) {
    $m = [regex]::Match($text, "(?m)^" + [regex]::Escape($key) + "=(.*)$")
    if (-not $m.Success) { return $null }
    return $m.Groups[1].Value.Trim()
}

$aipText = $null
if (Test-Path -LiteralPath $aipPath) {
    $aipText = [System.IO.File]::ReadAllText($aipPath)
}
if ($SyncAip) {
    if ($null -eq $aipText) {
        throw "Refusing: -SyncAip and Avalonia.aip is missing ($aipPath)."
    }
    $updated = [regex]::Replace($aipText, "(?m)^AppVersion=.*$", "AppVersion=$version")
    $updated = [regex]::Replace($updated, "(?m)^SetupFileName=.*$", "SetupFileName=$expectedSetup")
    if ($DryRun) {
        Write-Host "Would set Avalonia.aip AppVersion=$version"
        Write-Host "Would set Avalonia.aip SetupFileName=$expectedSetup"
    } else {
        $utf8bom = New-Object System.Text.UTF8Encoding $true
        if (-not $updated.EndsWith("`r`n")) { $updated += "`r`n" }
        [System.IO.File]::WriteAllText($aipPath, $updated, $utf8bom)
        $aipText = $updated
        Write-Host "Updated Avalonia.aip AppVersion=$version SetupFileName=$expectedSetup"
    }
}

Write-Host ""
Write-Host $(if ($DryRun) { "Dry run summary" } else { "Stage summary" })
$initCount = @($script:plan.Keys | Where-Object { $_.StartsWith("init-files\") }).Count
Write-Host "Files: $($script:plan.Count)"
Write-Host "init-files: $initCount"
$mb = "{0:N1}" -f ($script:bytes / 1MB)
Write-Host "Size: $mb MB"
Write-Host "Skipped forbidden: $($script:skipped.Count)"
foreach ($item in ($script:skipped | Sort-Object)) { Write-Host "  $item" }
Write-Host "csproj Version: $version"
if ($null -eq $aipText) {
    Write-Host "Avalonia.aip: missing"
} else {
    $appVersion = Read-AipValue $aipText "AppVersion"
    $setupName = Read-AipValue $aipText "SetupFileName"
    $sourceDir = Read-AipValue $aipText "SourceDir"
    $verMatch = $appVersion -eq $version
    $setupMatch = $setupName -eq $expectedSetup
    Write-Host "Avalonia.aip AppVersion match: $verMatch ($appVersion)"
    Write-Host "Avalonia.aip SetupFileName match: $setupMatch ($setupName)"
    if ([string]::IsNullOrWhiteSpace($sourceDir)) {
        Write-Host "Warning: Avalonia.aip SourceDir is empty."
    } else {
        $sourceFull = Normalize-Dir $sourceDir
        if ($sourceFull.Equals($outFull, [StringComparison]::OrdinalIgnoreCase)) {
            Write-Host "Avalonia.aip SourceDir match: True"
        } else {
            Write-Host "Warning: Avalonia.aip SourceDir is $sourceFull (stage is $outFull)."
        }
    }
}
Write-Host "Audit: PASS"
Write-Host "Stage: $outFull"
