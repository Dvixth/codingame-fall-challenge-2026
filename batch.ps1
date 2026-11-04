# Compare plusieurs fichiers bot sur les memes adversaires et les memes graines.
# Appel : & .\batch.ps1 -Files @('a.py','b.py') -Opponents @('default','6840512') -Seeds @('1','2')
param([string[]]$Files, [string[]]$Opponents, [string[]]$Seeds)
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$rows = @()
foreach ($f in $Files) { foreach ($o in $Opponents) { foreach ($s in $Seeds) {
    $out = & powershell -ExecutionPolicy Bypass -File "$here\test.ps1" -Opponent $o -File $f -Seed $s 2>&1
    $text = ($out | Out-String)
    $path = $null
    if ($text -match 'LOG: (.+)') { $path = $Matches[1].Trim() }
    if (-not $path -or -not (Test-Path $path)) { $rows += [pscustomobject]@{File=$f;Opp=$o;Seed=$s;Me="";Them="";Result="FAILED";Frames="";CapMe="";CapThem="";Errors="";Attacks=""}; continue }
    $lines = Get-Content $path
    $sc = ($lines | Select-String '^\s*scores:').Line
    $me = $null; $them = $null
    if ($sc -match '0=(-?\d+)\s+1=(-?\d+)') { $me = [int]$Matches[1]; $them = [int]$Matches[2] }
    $agent = -1; $att = 0; $err = 0; $last = 0; $c0 = 0; $c1 = 0
    foreach ($l in $lines) {
        if ($l -match '^frame (\d+) agent (\d)') { $last = [int]$Matches[1]; $agent = [int]$Matches[2] }
        elseif ($l -match 'stdout:.*ATTACK' -and $agent -eq 0) { $att++ }
        if ($l -match '\$0: .*(be applied|not available|Unknown command|Can''t attack)') { $err++ }
        if ($l -match '\$0 captured (\d+)') { $c0 += [int]$Matches[1] }
        if ($l -match '\$1 captured (\d+)') { $c1 += [int]$Matches[1] }
    }
    $res = if ($me -gt $them) { "WIN" } elseif ($me -lt $them) { "LOSS" } else { "DRAW" }
    $rows += [pscustomobject]@{File=$f;Opp=$o;Seed=$s;Me=$me;Them=$them;Result=$res;Frames=$last;CapMe=$c0;CapThem=$c1;Errors=$err;Attacks=$att}
}}}
$rows | Format-Table -AutoSize | Out-String -Width 220
"--- Resume"
$rows | Group-Object File, Opp | ForEach-Object {
    $w = ($_.Group | Where-Object Result -eq 'WIN').Count
    $fr = ($_.Group | Where-Object Frames -ne "" | Measure-Object Frames -Average).Average
    $cm = ($_.Group | Where-Object CapMe -ne "" | Measure-Object CapMe -Average).Average
    "{0} : {1} victoire(s) sur {2} | frames moy {3:N0} | captures moy {4:N1}" -f $_.Name, $w, $_.Count, $fr, $cm
}
