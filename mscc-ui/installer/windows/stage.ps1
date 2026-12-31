# stage.ps1 - refresh installer\windows\payload from the build outputs.
# Run after building the client and the Windows servers, then build MSCC.aip
# in Actual Installer. Fixed files (init-files, PSoC Firmware\PSoC Programmer, .bat/.vbs) live in
# payload\ and are not touched here; factory, firmware (Black Pill, Keyer, PSoC)
# and the build outputs are refreshed.

$ErrorActionPreference = 'Stop'
$here    = Split-Path -Parent $MyInvocation.MyCommand.Path
$payload = Join-Path $here 'payload'
$ui      = Resolve-Path (Join-Path $here '..\..')                  # mscc-ui
$wt      = Join-Path $ui 'windows-work-tree'
$rel     = Join-Path $ui 'Release\windows-wpf'
$client  = Join-Path $wt 'mscc-mscc\mscc-new\src\MSCC.Wpf\bin\Release\net9.0-windows'
$deploy  = Join-Path $wt 'mscc-mscc\mscc-new\deploy'
$factory = Resolve-Path (Join-Path $ui '..\factory')

# 2026-12-27 (Ron): stop before anything is copied if a PSoC tree has stored CW carrier code or a
# Release folder holds firmware that is not in radio-psoc-firmware\approved-firmware.txt.
$fwCheck = Resolve-Path (Join-Path $ui '..\tests\check-firmware.ps1')
& $fwCheck -Source -Release
if ($LASTEXITCODE) { throw 'firmware check failed, nothing copied (see above)' }

function Copy-Set($from, $names) {
    foreach ($n in $names) {
        $src = Join-Path $from $n
        if (-not (Test-Path $src)) { Write-Warning "missing: $src"; continue }
        Copy-Item $src $payload -Recurse -Force
        Write-Host "  $n"
    }
}

Write-Host "Servers ($rel)"
Copy-Set $rel @('ms-sdr-MKII.exe','mscc-recv.exe','Mscc-trans.exe',
                'portaudio_x86.dll','pthreadVC2.dll',
                'libusb-1.0.dll',   # 2026-11-16: ms-sdr 3.214+ (WinUSB, pill 3.17+ without Zadig)
                'msvcr100.dll',     # 2026-12-26: Visual C++ 2010 x86, needed by pthreadVC2.dll (all three servers)
                'vcruntime140.dll') # 2026-12-26: Visual C++ 2015-2022 x86, needed by libusb-1.0.dll (ms-sdr)
foreach ($n in 'msvcr100.dll','vcruntime140.dll') {   # without them the servers do not start on a clean PC
    if (-not (Test-Path (Join-Path $payload $n))) { throw "missing in payload: $n" } }

Write-Host "Client ($client)"
if (Test-Path $client) {
    Get-ChildItem $client -Exclude *.pdb | ForEach-Object {
        Copy-Item $_.FullName $payload -Recurse -Force; Write-Host "  $($_.Name)" }
} else { Write-Warning "missing: $client (dotnet build -c Release first)" }
# 2026-12-26: the System.IO.Ports package adds Android / Linux / Mac files to every build. Keep only
# runtimes\win: the client needs its System.IO.Ports.dll (the one in the main folder is a stand-in).
$rt = Join-Path $payload 'runtimes'
if (-not (Test-Path (Join-Path $rt 'win\lib\net9.0\System.IO.Ports.dll'))) { throw "missing in payload: runtimes\win System.IO.Ports.dll" }
Get-ChildItem $rt | Where-Object { $_.Name -ne 'win' } | Remove-Item -Recurse -Force

Write-Host "Scripts ($deploy)"
Copy-Set $deploy @('Start-MsccServers.bat','runhidden.vbs')
Copy-Set (Join-Path $ui '..\utility-scripts\Windows') @('zip-mscc-logs.cmd')   # Start menu: Zip MSCC log files

# 2026-12-30: the manual (SETTINGS, USER MANUAL button; F1; Start menu). Its cover must show this client's version.
$manual = Resolve-Path (Join-Path $ui '..\docs\manuals\MSCC-WPF-Manual.pdf')
Write-Host "Manual ($manual)"
$clientVer = (Get-Item (Join-Path $payload 'MSCC.Wpf.exe')).VersionInfo.FileVersion -replace '^(\d+\.\d+\.\d+).*', '$1'
if (-not (Get-Command pdftotext -ErrorAction SilentlyContinue)) { throw 'pdftotext (Poppler) not found: cannot check the version on the manual cover' }
$cover = (& pdftotext -l 1 "$manual" -) -join ' '
if ($cover -notmatch "Client version $([regex]::Escape($clientVer))(?!\d)") {
    throw "the manual's cover is not for client ${clientVer}: update docs\manuals\MSCC-WPF-Manual.md, make the PDF, run this again" }
New-Item -ItemType Directory -Force (Join-Path $payload 'Docs') | Out-Null
Copy-Item $manual (Join-Path $payload 'Docs') -Force

Write-Host "Factory ($factory)"
Copy-Item (Join-Path $factory '*') (Join-Path $payload 'factory') -Recurse -Force

$wtRoot = Resolve-Path (Join-Path $ui '..')
$bp      = Join-Path $payload 'Black Pill Firmware'
New-Item -ItemType Directory -Force $bp | Out-Null
$flash   = Join-Path $wtRoot 'firmware-programmers\windows\stm32-flash'
$rel25   = Join-Path $wtRoot 'psoc-replacement-stm32\proficio-stm32f411-25MHz\release'
Write-Host "Black Pill tools ($flash)"
Copy-Item (Join-Path $flash '*') $bp -Force
Write-Host "Black Pill 25 MHz ($rel25)"
# Only the approved version ships (Ron 2026-12-26): newer builds in release\ may be untested.
# Change this line when a new version has been tested on a radio. The Pi package takes the same files.
$bpVersion = '3.31'
$bpFiles = "BlackPill-25MHz-$bpVersion-app.bin", "BlackPill-25MHz-$bpVersion-boot-app.bin", 'bootload-PA8.bin'
foreach ($n in $bpFiles) {
    if (-not (Test-Path (Join-Path $rel25 $n))) { throw "missing Black Pill file: $n in $rel25" } }
Get-ChildItem $bp -File -Filter '*.bin' | Remove-Item -Force   # older firmware in the payload folder
foreach ($n in $bpFiles) {
    Copy-Item (Join-Path $rel25 $n) $bp -Force; Write-Host "  $n" }

# Keyer (PIC on the daughter board, 2026-11-12): update tool (keyer-flash.exe / -gui.exe, built
# by firmware-programmers\keyer-flash\build-exe.cmd) + the newest Keyer-MCU-app-<date>.hex (Pi /
# Windows update tool) and Keyer-MCU-full-<date>.hex (PICkit: bootloader + app). Old files removed.
$kf    = Join-Path $payload 'Keyer Firmware'
$kTool = Join-Path $wtRoot 'firmware-programmers\windows\keyer-flash'
$kRel  = Join-Path $wtRoot 'keyer-buffer\Release'
New-Item -ItemType Directory -Force $kf | Out-Null
Get-ChildItem $kf -File | Remove-Item -Force
Write-Host "Keyer ($kTool, $kRel)"
foreach ($n in 'keyer-flash.exe', 'keyer-flash-gui.exe') {
    Copy-Item (Join-Path $kTool $n) $kf -Force; Write-Host "  $n" }
$kRx  = '^Keyer-MCU-app-(\d{8})\.hex$'
$kApp = Get-ChildItem $kRel -File | Where-Object { $_.Name -match $kRx } |
        Sort-Object Name | Select-Object -Last 1
if (-not $kApp) { throw "no Keyer-MCU-app-<date>.hex in $kRel" }
$kFull = 'Keyer-MCU-full-' + ($kApp.Name -replace $kRx, '$1') + '.hex'
foreach ($n in $kApp.Name, $kFull) {
    Copy-Item (Join-Path $kRel $n) $kf -Force; Write-Host "  $n" }

# PSoC firmware: newest <Radio>-<major>.<minor>-WinUSB and -Zadig .hex/.cyacd from each tree's
# Release\ (two files of the same version since 2026-12-15: WinUSB = Windows' own driver, Zadig =
# libusb-win32 for HDSDR etc.; see radio-psoc-firmware\README.md)
$psocSrc = Join-Path $wtRoot 'radio-psoc-firmware'
$psocDst = Join-Path $payload 'PSoC Firmware'
$psoc = [ordered]@{   # payload folder = tree, file prefix
    'Proficio-legacy'   = 'Proficio-Ultimus-Legacy',   'Proficio-Legacy'
    'Geminus-MKII'      = 'Geminus-MKII',              'Geminus-MKII'
    'Proficio-MKII-PTT' = 'Proficio-Ultimus-MKII-PTT', 'Proficio-MKII-PTT'
    'Proficio-MKII-ATU' = 'Proficio-Ultimus-MKII-ATU', 'Proficio-MKII-ATU'
    'Geminus-legacy'    = 'Geminus-Legacy',            'Geminus-Legacy'
    'Ultimus-Legacy'    = 'Proficio-Ultimus-Legacy',   'Ultimus-Legacy'
    'Ultimus-MKII-ATU'  = 'Proficio-Ultimus-MKII-ATU', 'Ultimus-MKII-ATU'
    'Ultimus-MKII-PTT'  = 'Proficio-Ultimus-MKII-PTT', 'Ultimus-MKII-PTT'
}
Write-Host "PSoC firmware ($psocSrc)"
foreach ($dst in $psoc.Keys) {
    $tree, $prefix = $psoc[$dst]
    $rel = Join-Path $psocSrc "$tree\Release"
    $rx = '^' + [regex]::Escape($prefix) + '-(\d+)\.(\d+)-WinUSB\.hex$'
    $hex = Get-ChildItem $rel -Filter '*.hex' |
           Where-Object { $_.Name -match $rx } |
           Sort-Object { [int]($_.Name -replace $rx,'$1') }, { [int]($_.Name -replace $rx,'$2') } |
           Select-Object -Last 1
    if (-not $hex) { Write-Warning "no versioned -WinUSB firmware for $dst in $tree\Release"; continue }
    $ver = $hex.BaseName -replace '-WinUSB$',''
    $files = foreach ($v in 'WinUSB','Zadig') { foreach ($e in '.hex','.cyacd') { Join-Path $rel "$ver-$v$e" } }
    $missing = $files | Where-Object { -not (Test-Path $_) }
    if ($missing) { Write-Warning "missing for ${dst}: $($missing -join ', ') (python build-zadig.py)"; continue }
    $d = Join-Path $psocDst $dst
    New-Item -ItemType Directory -Force $d | Out-Null
    Get-ChildItem $d -File -Force | Remove-Item -Force
    Copy-Item $files $d -Force
    Write-Host "  $dst\$ver -WinUSB + -Zadig"
}

# firmware-files.txt: the current firmware files. The WPF client deletes any other .cyacd / .hex
# / .bin in these folders at start (the installer never removes old files; FirmwareCleanup.cs).
$fwList = Join-Path $payload 'firmware-files.txt'
$fwLines = @('# Current firmware files of this release (written by stage.ps1). At start the MSCC client',
             '# removes any other .cyacd / .hex / .bin in these folders: old files from earlier installs.')
$fwLines += Get-ChildItem (Join-Path $payload 'PSoC Firmware') -Recurse -File -Include '*.cyacd','*.hex'
$fwLines += Get-ChildItem (Join-Path $payload 'Black Pill Firmware') -File -Filter '*.bin'
$fwLines += Get-ChildItem (Join-Path $payload 'Keyer Firmware') -File -Filter '*.hex'
$fwLines = $fwLines | ForEach-Object { if ($_ -is [IO.FileInfo]) { $_.FullName.Substring($payload.Length).TrimStart('\') } else { $_ } }
Set-Content -Path $fwList -Value $fwLines -Encoding ascii
Write-Host "firmware-files.txt: $(($fwLines | Where-Object { $_ -notlike '#*' }).Count) files"

& $fwCheck -Payload
if ($LASTEXITCODE) { throw 'firmware check failed: do not build the installer from this payload (see above)' }

$files = Get-ChildItem $payload -Recurse -File
Write-Host ("payload: {0} files, {1:N1} MB" -f $files.Count, (($files | Measure-Object Length -Sum).Sum / 1MB))
