# Everything: firmware rules (check-firmware.ps1), server log texts (check-log-texts.ps1), the log zip utility (check-zip-logs.ps1), server tests (WSL Debian), Core / RADE tests (.NET) and compile checks of the client and the Windows servers.
#   .\run-tests.ps1              all
#   .\run-tests.ps1 -NoWindows   without the Windows compile check
# Nothing here opens USB, a sound card or the servers' real ports, or starts a server program.
param([switch]$NoWindows)
$env:MSCC_TESTS_ALL = '1'
$here = $PSScriptRoot
$linux = '/mnt/' + $here.Substring(0, 1).ToLower() + $here.Substring(2).Replace('\', '/')
$fail = 0
& "$here\check-firmware.ps1"; if ($LASTEXITCODE) { $fail++ }
& "$here\check-log-texts.ps1"; if ($LASTEXITCODE) { $fail++ }
powershell -NoProfile -ExecutionPolicy Bypass -File "$here\check-zip-logs.ps1"; if ($LASTEXITCODE) { $fail++ }
$win = if (-not $NoWindows) { Start-Job { param($f) powershell -NoProfile -ExecutionPolicy Bypass -File $f; "EXIT $LASTEXITCODE" } -ArgumentList "$here\check-windows-servers.ps1" }
$bld = Start-Job { param($l) wsl.exe -d Debian -- bash "$l/servers/build-tests.sh"; "EXIT $LASTEXITCODE" } -ArgumentList $linux
dotnet build "$here\..\mscc-ui\windows-work-tree\mscc-mscc\mscc-new\src\MSCC.Wpf\MSCC.Wpf.csproj" --nologo -v q -clp:ErrorsOnly "-p:CustomAfterMicrosoftCommonTargets=$here\no-side-effects.targets"
if ($LASTEXITCODE) { $fail++; '  FAIL  client does not compile' } else { '  ok  client (WPF) compiles' }
# The server test programs are finished before any test starts: a RADE client test uses one of them too.
$srv = $null
$r = @(Receive-Job $bld -Wait -AutoRemoveJob); $r | Where-Object { $_ -notlike 'EXIT *' }
if ($r[-1] -ne 'EXIT 0') { $fail++; '  FAIL  server test programs do not build; server tests not run' }
else { $srv = Start-Job { param($l) wsl.exe -d Debian -- env NOBUILD=1 bash "$l/servers/run-server-tests.sh"; "EXIT $LASTEXITCODE" } -ArgumentList $linux }
dotnet test "$here\MSCC.Tests" --nologo -v q -clp:ErrorsOnly; if ($LASTEXITCODE) { $fail++ }
if ($srv) { $r = @(Receive-Job $srv -Wait -AutoRemoveJob); $r | Where-Object { $_ -notlike 'EXIT *' }; if ($r[-1] -ne 'EXIT 0') { $fail++ } }
if ($win) { $r = Receive-Job $win -Wait -AutoRemoveJob; $r | Where-Object { $_ -notlike 'EXIT *' }; if ($r[-1] -ne 'EXIT 0') { $fail++ } }
if ($fail) { "`nFAILED: $fail part(s)" } else { "`nALL PASSED" }
exit $fail
