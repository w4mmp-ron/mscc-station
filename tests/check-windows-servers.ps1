# Compile the three Windows servers to a temp folder, to prove the sources build.
# No version bump, no copying (the projects' build events are off), no server is run.
# Then servers\test_win_audio.c: their sound device code with a pretended PortAudio (no sound card is opened),
# servers\test_wwv.c and servers\test_freq_cal.c: recv's WWV time decoder and FREQ CAL measurement through its real audio callback, and servers\test_tun_quiet.c: no noise burst at TUN.
# servers\test_win_meter.c: ms-sdr does not wait long for a WiFi SWR meter that stopped answering. servers\test_remote_level.c: Remote Phones level as the Pi.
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
if (-not $bad) {
    $vc = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -requires Microsoft.Component.MSBuild -property installationPath | Select-Object -First 1
    $bat = @('@echo off', "call `"$vc\VC\Auxiliary\Build\vcvars32.bat`" >nul 2>nul")
    foreach ($s in @('SDRcore-recv', '/DRECV'), @('SDRcore-trans', '')) {
        $o = Join-Path $out $s[0]; $src = Join-Path $win $s[0]
        New-Item -ItemType Directory -Force "$o\test" | Out-Null
        Copy-Item "$src\libs\pthreadVC2.dll" "$o\test"
        $objs = (Get-ChildItem "$o\obj\*.obj" | Where-Object Name -ne 'main.obj' | ForEach-Object { "`"$($_.FullName)`"" }) -join ' '
        $bat += "cd /d `"$o\test`"", 'del test_win_audio.exe 2>nul',
            ("cl /nologo /w /O2 /MT /DWIN32 /DNDEBUG /D_CONSOLE /FImfc.h /DMME_LIST_TEST /DDEAD_MS=200 /DLOOK_MS=50 /DRETRY_MS=500 $($s[1]) /I`"$src`" /I`"$src\sources`" /I`"$PSScriptRoot\servers`"" +
             " /c /Dmain=server_main `"$src\sources\main.c`" >build.log 2>&1 && cl /nologo /w /MT /DWIN32 /FImfc.h $($s[1]) /I`"$src`" /I`"$src\sources`" /I`"$PSScriptRoot\servers`" `"$PSScriptRoot\servers\test_win_audio.c`" main.obj $objs" +
             " `"$src\libs\pthreadVC2.lib`" /Fe:test_win_audio.exe user32.lib shell32.lib ole32.lib advapi32.lib /link /LTCG >>build.log 2>&1"),
            "if exist test_win_audio.exe (.\test_win_audio.exe) else (echo FAIL  $($s[0]) sound device test does not build & type build.log)",
            'if errorlevel 1 set BAD=1', 'if not exist test_win_audio.exe set BAD=1'
    }
    $src = Join-Path $win 'SDRcore-recv'
    Copy-Item "$src\libs\portaudio_x86.dll" "$out\SDRcore-recv\test"
    $objs = (Get-ChildItem "$out\SDRcore-recv\obj\*.obj" | Where-Object Name -ne 'main.obj' | ForEach-Object { "`"$($_.FullName)`"" }) -join ' '
    $bat += "cd /d `"$out\SDRcore-recv\test`"", 'del test_wwv.exe 2>nul',
        ("cl /nologo /w /O2 /MT /DWIN32 /DNDEBUG /D_CONSOLE /FImfc.h /I`"$src`" /I`"$src\sources`" /I`"$PSScriptRoot\servers`" `"$PSScriptRoot\servers\test_wwv.c`" $objs" +
         " `"$src\libs\pthreadVC2.lib`" `"$src\libs\portaudio_x86.lib`" user32.lib shell32.lib ole32.lib advapi32.lib /Fe:test_wwv.exe /link /LTCG >wwv-build.log 2>&1"),
        'if exist test_wwv.exe (.\test_wwv.exe) else (echo FAIL  WWV test does not build & type wwv-build.log)',
        'if errorlevel 1 set BAD=1', 'if not exist test_wwv.exe set BAD=1'
    $bat += "cd /d `"$out\SDRcore-recv\test`"", 'del test_freq_cal.exe 2>nul',
        ("cl /nologo /w /O2 /MT /DWIN32 /DNDEBUG /D_CONSOLE /FImfc.h /I`"$src`" /I`"$src\sources`" /I`"$PSScriptRoot\servers`" `"$PSScriptRoot\servers\test_freq_cal.c`" $objs" +
         " `"$src\libs\pthreadVC2.lib`" `"$src\libs\portaudio_x86.lib`" user32.lib shell32.lib ole32.lib advapi32.lib /Fe:test_freq_cal.exe /link /LTCG >freq-cal-build.log 2>&1"),
        'if exist test_freq_cal.exe (.\test_freq_cal.exe) else (echo FAIL  FREQ CAL test does not build & type freq-cal-build.log)',
        'if errorlevel 1 set BAD=1', 'if not exist test_freq_cal.exe set BAD=1'
    $bat += "cd /d `"$out\SDRcore-recv\test`"", 'del test_tun_quiet.exe 2>nul',
        ("cl /nologo /w /O2 /MT /DWIN32 /DNDEBUG /D_CONSOLE /FImfc.h /I`"$src`" /I`"$src\sources`" /I`"$PSScriptRoot\servers`" `"$PSScriptRoot\servers\test_tun_quiet.c`" $objs" +
         " `"$src\libs\pthreadVC2.lib`" `"$src\libs\portaudio_x86.lib`" user32.lib shell32.lib ole32.lib advapi32.lib /Fe:test_tun_quiet.exe /link /LTCG >tun-quiet-build.log 2>&1"),
        'if exist test_tun_quiet.exe (.\test_tun_quiet.exe) else (echo FAIL  TUN test does not build & type tun-quiet-build.log)',
        'if errorlevel 1 set BAD=1', 'if not exist test_tun_quiet.exe set BAD=1'
    $bat += "cd /d `"$out\SDRcore-recv\test`"", 'del test_remote_level.exe 2>nul',
        ("cl /nologo /w /O2 /MT /DWIN32 /DNDEBUG /D_CONSOLE /FImfc.h /I`"$src`" /I`"$src\sources`" /I`"$PSScriptRoot\servers`" `"$PSScriptRoot\servers\test_remote_level.c`"" +
         " `"$src\libs\pthreadVC2.lib`" ws2_32.lib /Fe:test_remote_level.exe >remote-level-build.log 2>&1"),
        'if exist test_remote_level.exe (.\test_remote_level.exe) else (echo FAIL  Remote Phones level test does not build & type remote-level-build.log)',
        'if errorlevel 1 set BAD=1', 'if not exist test_remote_level.exe set BAD=1'
    $ms = Join-Path $win 'ms-sdr-MKII'; $mt = "$out\ms-sdr-MKII\test"
    New-Item -ItemType Directory -Force $mt | Out-Null
    Copy-Item "$ms\libs\pthreadVC2.dll" $mt
    $bat += "cd /d `"$mt`"", 'del test_win_meter.exe 2>nul',
        ("cl /nologo /w /O2 /MT /DWIN32 /DNDEBUG /D_CONSOLE /DMFC /FImfc.h /I`"$ms\source`" `"$PSScriptRoot\servers\test_win_meter.c`"" +
         " `"$ms\libs\pthreadVC2.lib`" ws2_32.lib /Fe:test_win_meter.exe >build.log 2>&1"),
        'if exist test_win_meter.exe (.\test_win_meter.exe) else (echo FAIL  SWR meter test does not build & type build.log)',
        'if errorlevel 1 set BAD=1', 'if not exist test_win_meter.exe set BAD=1'
    $bat += 'if defined BAD exit /b 1', 'exit /b 0'
    Set-Content "$out\test.cmd" $bat -Encoding ascii
    $r = cmd /c "$out\test.cmd"
    if ($LASTEXITCODE) { $bad++; $r } else { $r | Where-Object { $_ -match 'checks,' } }
}
exit $bad
