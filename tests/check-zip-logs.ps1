# utility-scripts\Windows\zip-mscc-logs.cmd: runs it on made-up logs in a temporary folder and reads the zip.
# The real logs, the real Desktop and the message window are not used.
param([string]$RealLogs)    # -RealLogs <folder>: clean copies of real logs instead, and leave them in <temp>\out for a look
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$script:bad = 0; $script:count = 0
function Check($ok, $what) { $script:count++; if ($ok) { "  ok    $what" } else { $script:bad++; "  FAIL  $what" } }
$latin = [Text.Encoding]::GetEncoding(28591); $utf8 = New-Object Text.UTF8Encoding $false
$tmp = Join-Path $env:TEMP ('mscc-ziptest-' + [guid]::NewGuid().ToString('N')); $app = Join-Path $tmp 'MSCC-NET9'; $logs = Join-Path $app 'logs'
$desk = Join-Path $tmp 'desk'; $unpacked = Join-Path $tmp 'out'
[void](New-Item -ItemType Directory $logs, $desk, $unpacked, "$logs\sub")
$src = [IO.File]::ReadAllText("$PSScriptRoot\..\utility-scripts\Windows\zip-mscc-logs.cmd")
foreach ($swap in @("[Environment]::GetFolderPath('Desktop')", "'$desk'"), @('Show-Message $text $icon', '$script:said = $text'),
                  @('Show-Message "The log files were not saved.', '$script:said = "The log files were not saved.')) {
    if (-not $src.Contains($swap[0])) { "  FAIL  test is out of date: $($swap[0])"; exit 1 }
    $src = $src.Replace($swap[0], $swap[1]) }
$src = [regex]::Replace($src, '" ''Error''', '"').Replace("'Error'", '')
$old = $env:LOCALAPPDATA, $env:USERNAME, $env:USERPROFILE, $env:COMPUTERNAME
function Run-Zip { $script:said = ''; Invoke-Expression $src; Get-ChildItem $desk -Filter *.zip | ForEach-Object { [IO.Compression.ZipFile]::ExtractToDirectory($_.FullName, $unpacked); Remove-Item $_.FullName } }
try {
    if ($RealLogs) {
        Copy-Item "$RealLogs\*" $logs -Recurse; $ini = Join-Path (Split-Path $RealLogs) 'MSCC_Client.ini'; if (Test-Path $ini) { Copy-Item $ini $app }
        $env:LOCALAPPDATA = $tmp; $t = Get-Date; Run-Zip; "$script:said"; "seconds: $([Math]::Round(((Get-Date) - $t).TotalSeconds, 1))"; "in: $logs"; "out: $unpacked"; return }
    $user = 'J' + [char]0xF6 + 'rg Smith'
    [IO.File]::WriteAllText("$app\MSCC_Client.ini", "HOST_RECENT=127.0.0.1,proficio,shack-pi,myradio.example.net,shack-pc;`r`nFDVR_CALLSIGN=W1XYZ;`r`nFDVR_GRID=FM19AB;`r`n", $utf8)
    $keep = @('[30:16:31:12:519][41] Parse. G_Client_Host_Name: 127.0.0.1', 'listening UDP 0.0.0.0:6999', 'Radio model: Proficio (from FW)', 'MSCC-VERSION sdrcore-recv 3.172',
        'System.IO.Ports, Version=9.0.0.0, Culture=neutral', 'version 10.0.19045.1', 'opcode 0x9E (CMD_SET_X) len=5 payload=C0-A8-0C-E0', 'C:\Users\Public\x', 'MSCC.Core::Radio::Start 10:55:41',
        ' Send KEYER_MEM 0x9C STORE_BEGIN', 'opcode 0x9C (CMD_SET_KEYER_MEMORY) len=2 payload=01', 'Phones -> 9 ''Samsung (AMD High Definition Au''', 'tuned to K9ZZZ 14.236 MHz')
    $client = $keep + @("Path: C:\Users\$user\AppData\Local\MSCC-NET9", "Path: C:/Users/$user/AppData", "user $user logged on", 'on SHACK-PC and shack-pc.local', 'peer 192.168.12.224:8889, again 192.168.12.224',
        'peer 192.168.12.22', 'Remote=8.8.4.4.', 'v6 fe80::1c2d:3e4f:5a6b:7c8d%4 and 2001:db8:0:1:2:3:4:5 and ::1', 'Invalid IP address or hostname ''myradio.example.net''', 'connect shack-pi:8888', 'call W1XYZ grid fm19ab, W1XYZ/P',
        'mail joe.ham@example.org', ' Keyer memory store slot 0 (19 chars): "CQ DE "X" Joe BOSTON"', " Send KEYER_MEM 0x9C 'J'", 'opcode 0x9C (CMD_SET_KEYER_MEMORY) len=2 payload=4A', 'opcode 0x9A (CMD_SET_REMOTE_RX_HOST) len=5 payload=C0-A8-0C-E0', 'the end')
    [IO.File]::WriteAllText("$logs\mscc.log", ($client -join "`r`n") + "`r`n", $utf8)
    [IO.File]::WriteAllText("$logs\sub\ms-sdr.log", "Path: C:\Users\$user\x`r`nuser $user`r`npeer 192.168.12.22`nplain`r`n", [Text.Encoding]::Default)
    [IO.File]::WriteAllText("$logs\empty.log", ''); [IO.File]::WriteAllBytes("$logs\core.dmp", [byte[]](1, 0, 74, 111)); [IO.File]::WriteAllText("$logs\locked.log", 'x')
    $before = Get-ChildItem $logs -Recurse -File | ForEach-Object { [Convert]::ToBase64String([IO.File]::ReadAllBytes($_.FullName)) }
    $open = New-Object IO.FileStream("$logs\mscc.log", 'Open', 'ReadWrite', 'ReadWrite'); $lock = New-Object IO.FileStream("$logs\locked.log", 'Open', 'ReadWrite', 'None')
    $env:LOCALAPPDATA = $tmp; $env:USERNAME = $user; $env:USERPROFILE = "C:\Users\$user"; $env:COMPUTERNAME = 'SHACK-PC'
    Run-Zip
    $open.Dispose(); $lock.Dispose()
    Check ($script:said -match '3 log files saved' -and $script:said -match 'Left out.*core\.dmp' -and $script:said -match 'locked\.log') 'three logs saved; the dump and the locked file are left out and named'
    $m = $latin.GetString([IO.File]::ReadAllBytes("$unpacked\mscc.log")); $s = $latin.GetString([IO.File]::ReadAllBytes("$unpacked\sub\ms-sdr.log")); $lines = $m -split "`r`n"
    $all = $m + $s
    foreach ($p in 'Smith', 'J.{1,2}rg', 'shack', 'myradio', 'W1XYZ', 'FM19AB', '192\.168', '8\.8\.4\.4', 'fe80', '2001:', 'joe', 'boston', 'payload=4A', "0x9C 'J'", 'HOST\) len=5 payload=C0') { Check ($all -notmatch $p) "gone: $p" }
    foreach ($k in $keep) { Check ($lines -ccontains $k) "unchanged: $k" }
    Check ($lines.Count -eq $client.Count + 1 -and $lines[-2] -eq 'the end') 'no line lost'
    Check ($m -match 'peer (ADDRESS-\d+):8889, again \1' -and $m -match 'peer (ADDRESS-\d+)\r' ) 'one address, one label; the port stays'
    $two = [regex]::Match($m, 'peer (ADDRESS-\d+)\r').Groups[1].Value
    Check ($s -match "peer $two\n") 'the same label in the other file'
    Check ($m -match 'C:\\Users\\USER\\AppData\\Local\\MSCC-NET9' -and $s -match 'C:\\Users\\USER\\x') 'the rest of a path stays'
    Check ($m -match 'and ::1') '::1 stays'
    Check ((Get-Item "$unpacked\empty.log").Length -eq 0) 'an empty log is fine'
    Check (-not (Compare-Object $before (Get-ChildItem $logs -Recurse -File | ForEach-Object { [Convert]::ToBase64String([IO.File]::ReadAllBytes($_.FullName)) }))) 'the log files on the PC are not changed'
    "zip logs: $script:count checks, $script:bad failed"
}
finally {
    $env:LOCALAPPDATA, $env:USERNAME, $env:USERPROFILE, $env:COMPUTERNAME = $old
    if (-not $RealLogs) { Remove-Item $tmp -Recurse -Force }
}
exit [int]($script:bad -gt 0)
