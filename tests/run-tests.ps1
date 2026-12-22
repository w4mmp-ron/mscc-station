# Everything: server tests (WSL Debian), Core / RADE tests (.NET), Windows server compile check.
#   .\run-tests.ps1              all
#   .\run-tests.ps1 -NoWindows   without the Windows compile check
# Nothing here opens USB, a sound card or the servers' real ports, or starts a server program.
param([switch]$NoWindows)
$env:MSCC_TESTS_ALL = '1'
$here = $PSScriptRoot
$linux = '/mnt/' + $here.Substring(0, 1).ToLower() + $here.Substring(2).Replace('\', '/')
$fail = 0
$win = if (-not $NoWindows) { Start-Job { param($f) powershell -NoProfile -ExecutionPolicy Bypass -File $f; "EXIT $LASTEXITCODE" } -ArgumentList "$here\check-windows-servers.ps1" }
wsl.exe -d Debian -- bash "$linux/servers/run-server-tests.sh"; if ($LASTEXITCODE) { $fail++ }
dotnet test "$here\MSCC.Tests" --nologo -v q -clp:ErrorsOnly; if ($LASTEXITCODE) { $fail++ }
if ($win) { $r = Receive-Job $win -Wait -AutoRemoveJob; $r | Where-Object { $_ -notlike 'EXIT *' }; if ($r[-1] -ne 'EXIT 0') { $fail++ } }
if ($fail) { "`nFAILED: $fail part(s)" } else { "`nALL PASSED" }
exit $fail
