# The servers' texts (logs, messages) use plain ASCII only: a long dash or an arrow shows as garbage in many log viewers.
# Comments in the sources may contain anything.
$root = Split-Path $PSScriptRoot -Parent
$token = [regex]'(?s)//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|''(?:\\.|[^''\\\n])*'''
$bad = 0; $files = 0
foreach ($t in 'mscc-ui\windows-work-tree\ms-sdr-MKII', 'mscc-ui\windows-work-tree\SDRcore-recv', 'mscc-ui\windows-work-tree\SDRcore-trans',
        'rpi\ms-sdr-linux', 'rpi\SDRcore-recv-linux', 'rpi\SDRcore-trans-linux') {
    foreach ($f in Get-ChildItem (Join-Path $root $t) -Recurse -Include *.c, *.h, *.cpp) {
        $files++
        $s = [IO.File]::ReadAllText($f.FullName)
        if ($s -notmatch '[^\x00-\x7F]') { continue }
        foreach ($m in $token.Matches($s)) {
            if ($m.Value[0] -eq '"' -and $m.Value -match '[^\x00-\x7F]') {
                $bad++
                "  FAIL  $($f.FullName.Substring($root.Length + 1)):$($s.Substring(0, $m.Index).Split("`n").Count): special character in $($m.Value)"
            }
        }
    }
}
if (-not $files) { $bad++; '  FAIL  no server sources found' }
if (-not $bad) { "  ok  server log texts use plain characters only ($files files)" }
exit $bad
