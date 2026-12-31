# Windows only. Talk to hai about markets; say "play 7" and hai proposes game 7. Nothing runs until you type y.
# hai only proposes (house rule). This script checks the proposal is the one allowed command, and the game's own rules check every move.
# hai also speaks for the computer players of a CUSTOM game: "why did bot-2 buy?" and "lesson: buy under book more". A lesson is shown first and
# taught only after y, through dsr_op. -Desk is the game's folder (default: this game's own). Why and lessons are read and written nowhere else.
param([string]$Hai = "$env:USERPROFILE\tools\hai", [int]$Seed = -1, [int]$Months = 36, [string]$Say, [string]$Desk)
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$dsr = Split-Path -Parent $here
if (-not $Desk) { $Desk = $dsr }
$work = Join-Path $Hai 'games'; New-Item -ItemType Directory -Force "$work\desk" | Out-Null
[Console]::OutputEncoding = [Text.Encoding]::UTF8

function Invoke-Game([int]$g) {
    $log = "$work\game-$g.log"
    & "$dsr\ops\+x\dsr_player_op.exe" league $dsr.Replace('\','/') "$work/desk".Replace('\','/') $log.Replace('\','/') $g 1 $Months 10000 hai
    $moves = @(Select-String -Path $log -Pattern '^MOVE\|hai\|' | ForEach-Object { $_.Line.Split('|')[2] })
    "hai made $($moves.Count) moves. The first ten:"; $moves | Select-Object -First 10 | ForEach-Object { "  $_" }
    Select-String -Path $log -Pattern '^GAME\|' | ForEach-Object { "worth at the end, in dollars: {0:N0} (started with 10,000)" -f ([double]($_.Line.Split('=')[-1]) / 100) }
    "every move is in $log"
}
function Get-Reply([string]$line) {
    @($line | & "$Hai\hai.exe" "$Hai\data" "$Hai\chat.ledger" | Where-Object { $_ -match '^(hai> |  why: )' } | ForEach-Object { $_ -replace '^hai> ', '' } | Where-Object { $_ })
}
# dsr_op, called the way its CALL row in packs\lessons.pdl says
function Invoke-Desk([string]$what, [string]$feature, [string]$delta) {
    $row = @(Get-Content "$here\packs\lessons.pdl" | Where-Object { $_ -like "CALL|$what|*" })[0]
    $house = (Resolve-Path "$dsr\..\..").Path.Replace('\','/')
    $a = @($row.Split('|')[2].Split(' ') | ForEach-Object { $_.Replace('{desk}', $Desk.Replace('\','/')).Replace('{house}', $house).Replace('{feature}', $feature).Replace('{delta}', $delta) })
    & "$dsr\ops\+x\dsr_op.exe" @a 2>&1 | ForEach-Object { "$_" }
}
# the weights as `dsr_op weights` prints them, in a temporary file; "-" when this dsr_op cannot say
function Get-Weights {
    # only a custom game has this file; anywhere else dsr_op is not called at all
    if (-not (Test-Path "$Desk\state\botwhy.txt")) { $script:noweights = 'there is no custom game at this desk (no state\botwhy.txt).'; return '-' }
    $out = @(Invoke-Desk 'weights')
    if ($LASTEXITCODE -ne 0 -or -not $out) { $script:noweights = $out -join ' '; return '-' }
    $f = [IO.Path]::GetTempFileName(); Set-Content -Path $f -Value $out -Encoding ASCII; $f
}
# A line about the computer players. Returns $false when it is not one, so hai answers it
function Test-BotLine([string]$line) { $line -match '^\s*lesson\b' -or ($line -match '\bbots?\b|\bbot-?\d' -and $line -match '\bwhy\b|\bwhat did\b') }
function Invoke-BotLine([string]$line, [bool]$ask) {
    $w = Get-Weights
    try {
        if ($line -notmatch '^\s*lesson\b') { $line | & "$Hai\hai_bots.exe" why "$here\packs\botwords.pdl" "$Desk\state\botwhy.txt" $w; return }
        if ($w -eq '-') { "Nothing can be taught here. $script:noweights"; return }
        $out = @($line | & "$Hai\hai_bots.exe" lesson "$here\packs\lessons.pdl" $w)
        $out | Where-Object { $_ -notlike 'TEACH|*' }
        $t = @($out | Where-Object { $_ -like 'TEACH|*' })
        if (-not $t) { return }
        if (-not $ask) { 'Nothing was taught: run me without -Say to answer y or n.'; return }
        'This is for the computer players of this custom game.' | Out-Host
        if ((Read-Host 'Teach it? (y/n)') -ne 'y') { 'Not taught.'; return }
        $p = $t[0].Split('|'); $said = @(Invoke-Desk 'teach' $p[1] $p[2])
        if ($LASTEXITCODE -eq 0) { 'Taught.'; $said } else { "Not taught. The game said: $($said -join ' ')" }
    } finally { if ($w -ne '-') { Remove-Item $w } }
}

if ($Seed -ge 0) { Invoke-Game $Seed; return }
if (-not (Test-Path "$Hai\hai.exe") -or -not (Test-Path "$Hai\hai_bots.exe")) { throw "build it first: $here\build-win.ps1" }
if ($Say) { if (Test-BotLine $Say) { Invoke-BotLine $Say $false } else { Get-Reply $Say }; return }
'Ask about: strategy, book, flip, commodities, bonds, bank, startup, management, tax, supply. Say "play 7" to have it play.'
'Custom game: ask "why did bot-2 buy?" or teach "lesson: buy under book more". "quit" leaves.'
while (($line = Read-Host 'you') -ne 'quit') {
    if (Test-BotLine $line) { Invoke-BotLine $line $true | Out-Host; continue }
    $r = Get-Reply $line; $r
    if (($r -join ' ') -match 'would propose: hai/play-win\.ps1 -Seed (\d+)') { if ((Read-Host 'Run it? (y/n)') -eq 'y') { Invoke-Game ([int]$Matches[1]) } }
}
