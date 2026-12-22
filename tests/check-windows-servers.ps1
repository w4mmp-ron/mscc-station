# Compile the three Windows servers to a temp folder, to prove the sources build.
# No version bump, no copying (the projects' build events are off), nothing is run.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$win = Join-Path $root 'mscc-ui\windows-work-tree'
$out = Join-Path $env:TEMP 'mscc-tests-win'
$msb = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
$jobs = foreach ($p in 'ms-sdr-MKII\ms-sdr.vcxproj', 'SDRcore-recv\SDRcore.vcxproj', 'SDRcore-trans\SDRcore.vcxproj') {
    $name = Split-Path $p
    $o = Join-Path $out $name
    New-Item -ItemType Directory -Force $o | Out-Null
    $a = @("`"$win\$p`"", '/nologo', '/v:m', '/m', '/p:Configuration=MFC', '/p:Platform=Win32', "/p:OutDir=$o\", "/p:IntDir=$o\obj\",
        '/p:PreBuildEventUseInBuild=false', '/p:PostBuildEventUseInBuild=false')
    $proc = Start-Process $msb $a -NoNewWindow -PassThru -RedirectStandardOutput "$o\build.log"
    $null = $proc.Handle       # keeps ExitCode readable after the process ends
    [pscustomobject]@{ Name = $name; Log = "$o\build.log"; Proc = $proc }
}
$bad = 0
foreach ($j in $jobs) {
    $j.Proc.WaitForExit()
    $err = @(Select-String -Path $j.Log -Pattern ': (fatal )?error ')
    if ($j.Proc.ExitCode -ne 0 -or $err.Count) { $bad++; "FAIL  $($j.Name)"; $err | Select-Object -First 15 | ForEach-Object { '      ' + $_.Line.Trim() } }
    else { "  ok  $($j.Name) (Windows) compiles" }
}
exit $bad
