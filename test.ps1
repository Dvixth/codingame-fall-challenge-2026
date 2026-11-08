# Lance une partie de test sur CodinGame et enregistre le log.
# Usage : .\test.ps1 [-Opponent boss|default|me|<agent_id>] [-File bot.py] [-Seed 12]
param([string]$Opponent = "boss", [string]$File = "bot.py", [string]$Seed = "", [string]$Language = "Python3")
$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$t = (Get-Content -Raw "$env:USERPROFILE\.config\codingame\token").Trim()
$h = @{ Authorization = "Bearer $t" }
$api = "https://www.codingame.com/api/v1"
$body = @{ language = $Language; code = [IO.File]::ReadAllText((Join-Path $here $File)); opponents = @($Opponent) }
if ($Seed) { $body.game_options = "seed=$Seed" }
$json = $body | ConvertTo-Json -Depth 4
$r = Invoke-RestMethod -Method Post -Headers $h -ContentType "application/json; charset=utf-8" `
    -Uri "$api/challenges/fall-challenge-2026/test-games?wait=30" -Body ([Text.Encoding]::UTF8.GetBytes($json))
while (-not $r.log -and $r.status -ne "failed") {
    $r = Invoke-RestMethod -Headers $h -Uri "$api/test-games/$($r.test_game_id)?wait=30&format=json"
}
New-Item -ItemType Directory -Force (Join-Path $here "logs") | Out-Null
$out = Join-Path $here ("logs\test-{0}-{1}.log" -f $Opponent, (Get-Date -Format "yyyyMMdd-HHmmss"))
if ($r.log) { $txt = if ($r.log -is [string]) { $r.log } else { $r.log | ConvertTo-Json -Depth 20 }; [IO.File]::WriteAllText($out, $txt); "LOG: $out" } else { $r | ConvertTo-Json -Depth 6 }
"status=$($r.status) limits: tests_left=$($r.limits.test_games.remaining)"


