# Firmware rules that must never be broken (Ron, 2026-12-27). Run by run-tests.ps1 and stage.ps1.
#   -Source    no stored CW carrier code in the five PSoC trees (comments don't count)
#   -Release   every firmware file in the PSoC Release folders is on the approved list
#   -Payload   the installer payload holds exactly the approved firmware files, unchanged
# Without a switch: -Source and -Payload.
# The list is radio-psoc-firmware\approved-firmware.txt. Add a file only after Ron approves it.
param([switch]$Source, [switch]$Release, [switch]$Payload, [string]$Root = (Split-Path -Parent $PSScriptRoot))
$ErrorActionPreference = 'Stop'
if (-not ($Source -or $Release -or $Payload)) { $Source = $true; $Payload = $true }
$bad = @()
$psoc = Join-Path $Root 'radio-psoc-firmware'
$trees = 'Proficio-Ultimus-Legacy', 'Proficio-Ultimus-MKII-PTT', 'Proficio-Ultimus-MKII-ATU', 'Geminus-Legacy', 'Geminus-MKII'

# SHA256 without CR for the text files (.hex, .cyacd): git may change their line ends
function Get-Sum($path) {
    [byte[]]$b = [IO.File]::ReadAllBytes($path)
    if ($path -match '\.(hex|cyacd)$') {
        $l1 = [Text.Encoding]::GetEncoding(28591)
        $b = $l1.GetBytes($l1.GetString($b).Replace("`r", ''))
    }
    $s = [Security.Cryptography.SHA256]::Create()
    ([BitConverter]::ToString($s.ComputeHash($b)) -replace '-', '').ToLower()
}

if ($Source) {
    $rx = '(?i)cw_?carrier|cwcar|PCM3060_Car|\bcar_(active|pending|got|fill|applied)\b|\bCAR_NONE\b|\bcase\s+0x15\b'
    foreach ($t in $trees) {
        $files = @()
        if (Test-Path (Join-Path $psoc $t)) {
            $files = @(Get-ChildItem (Join-Path $psoc $t) -Recurse -File |
                Where-Object { $_.Extension -in '.c', '.h' -and $_.FullName -notmatch '\\(Generated_Source|codegentemp|DP8051|bootloader)\\' })
        }
        if (-not ($files | Where-Object { $_.Name -eq 'usbvend01.c' })) { $bad += "${t}: firmware source not found"; continue }
        foreach ($f in $files) {
            # take comments out, keep the line numbers
            $code = [regex]::Replace([IO.File]::ReadAllText($f.FullName), '"(?:\\.|[^"\\\r\n])*"|//[^\r\n]*|/\*[\s\S]*?\*/',
                { param($m) if ($m.Value[0] -eq '"') { $m.Value } else { $m.Value -replace '[^\n]', ' ' } })
            $n = 0
            foreach ($line in $code -split "`n") {
                $n++
                if ($line -match $rx) { $bad += "stored CW carrier code: $t\$($f.Name):$n  $($line.Trim())" }
            }
        }
    }
}

if ($Release -or $Payload) {
    $ok = @{}; $byName = @{}
    foreach ($line in Get-Content (Join-Path $psoc 'approved-firmware.txt')) {
        if ($line -match '^([0-9a-f]{64})  (.+)$') { $ok[$Matches[2]] = $Matches[1]; $byName[(Split-Path -Leaf $Matches[2])] = $Matches[1] }
    }
    if (-not $ok.Count) { $bad += 'approved-firmware.txt is empty' }
}
if ($Release) {
    foreach ($t in $trees) {
        foreach ($f in Get-ChildItem (Join-Path $psoc "$t\Release") -Recurse -File | Where-Object { $_.Extension -in '.hex', '.cyacd' }) {
            if ($byName[$f.Name] -ne (Get-Sum $f.FullName)) { $bad += "firmware not approved: $t\Release\$($f.Name)" }
        }
    }
}
if ($Payload) {
    $p = Join-Path $Root 'mscc-ui\installer\windows\payload'
    $seen = @{}
    foreach ($d in 'PSoC Firmware', 'Black Pill Firmware', 'Keyer Firmware') {
        foreach ($f in Get-ChildItem (Join-Path $p $d) -Recurse -File | Where-Object { $_.Extension -in '.hex', '.cyacd', '.bin' }) {
            $rel = $f.FullName.Substring($p.Length + 1); $seen[$rel] = 1
            if ($ok[$rel] -ne (Get-Sum $f.FullName)) { $bad += "firmware not approved: payload\$rel" }
        }
    }
    foreach ($k in $ok.Keys) { if (-not $seen[$k]) { $bad += "approved firmware missing: payload\$k" } }
}

$what = @(if ($Source) { 'no CW carrier code in the 5 PSoC trees' }; if ($Release) { 'Release folders approved' }; if ($Payload) { "$($ok.Count) installer firmware files approved" }) -join ', '
if ($bad) { $bad | ForEach-Object { "  FAIL  $_" }; exit 1 }
"  ok  firmware: $what"
exit 0
