# button.ps1 - cli-hq on Windows (2026-12-24), the twin of button.sh.
#   run        build when a source is newer, then open one terminal window (each window has its own folder instances\<id>)
#   quit [id]  close one window, or all of them
# The programs are built through the harness's gcc front (win_gcc_op.c), which gives them forkpty on a Windows pseudo console (Windows 10 1809 or newer).
# Shell of a tab: the sh of Git for Windows, or cmd.exe when Git is not installed. CLI_HQ_SHELL and SHELL still win.
param([string]$Action = 'run', [string]$Id = '')
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$house = (Resolve-Path -LiteralPath (Join-Path $here '..\..')).Path
$bin = Join-Path $house '_.monads\_.livedesk-taskbar\ops\+x\khtpm_core_render.exe'
$ops = Join-Path $here 'ops'; $x = Join-Path $ops '+x'; $mgr = Join-Path $x 'cli_hq_manager.+x'; $pty = Join-Path $x 'pty_op'
$root = Join-Path $here 'instances'

function Get-WindowPid([string]$dir) {      # the renderer recorded for this window, only while that process still shows this window's own page
    $f = Join-Path $dir 'state\renderer.pid'; if (-not (Test-Path -LiteralPath $f)) { return 0 }
    $p = 0; if (-not [int]::TryParse(([string](Get-Content -LiteralPath $f -TotalCount 1)).Trim(), [ref]$p) -or $p -le 0) { return 0 }
    $c = Get-CimInstance Win32_Process -Filter "ProcessId=$p" -ErrorAction SilentlyContinue
    if ($c -and $c.Name -eq 'khtpm_core_render.exe' -and $c.CommandLine -and $c.CommandLine.Contains((Split-Path -Leaf $dir)) -and $c.CommandLine.Contains('cli-hq.xhtpm')) { return $p }
    return 0
}
function Stop-Window([string]$dir) {      # the manager sees its owner go and ends its programs
    $p = Get-WindowPid $dir; if ($p) { Stop-Process -Id $p -Force -ErrorAction SilentlyContinue }
    $f = Join-Path $dir 'state\renderer.pid'; if (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f -Force }
    return [int]($p -ne 0)
}
function Get-Windows { if (Test-Path -LiteralPath $root) { Get-ChildItem -LiteralPath $root -Directory | Where-Object { $_.Name -cmatch '\A[0-9a-f]{8}\z' } } }

if ($Action -eq 'quit') {
    if ($Id) {
        if ($Id -cnotmatch '\A[0-9a-f]{8}\z') { Write-Host "cli-hq: bad id '$Id'"; exit 2 }
        $d = Join-Path $root $Id; if (-not (Test-Path -LiteralPath $d)) { Write-Host "cli-hq: no window $Id"; exit 1 }
        [void](Stop-Window $d); Write-Host "cli-hq $Id stopped"; exit 0
    }
    $n = 0; foreach ($d in @(Get-Windows)) { $n += Stop-Window $d.FullName }
    Write-Host "cli-hq stopped ($n window(s))"; exit 0
}
if ($Action -ne 'run') { Write-Host 'usage: button.ps1 run | quit [id]'; exit 2 }

if (-not (Test-Path -LiteralPath $bin)) { Write-Host "cli-hq: missing renderer $bin (run build_khtpm_strip_win.ps1 first)"; exit 1 }
$newest = (Get-ChildItem -LiteralPath $ops -File | Where-Object { $_.Extension -in '.c', '.inc' } | Measure-Object LastWriteTimeUtc -Maximum).Maximum
$stale = $false; foreach ($b in $mgr, $pty) { if (-not (Test-Path -LiteralPath $b) -or (Get-Item -LiteralPath $b).LastWriteTimeUtc -lt $newest) { $stale = $true } }
if ($stale) {
    $h = Join-Path $house '&.widgits\_shared-lib\harness\ops'; $gcc = Join-Path $h '+x\win-path\gcc.exe'
    if (-not (Test-Path -LiteralPath $gcc)) { & (Join-Path $h 'build_harness_ops_win.ps1') }
    New-Item -ItemType Directory -Force -Path $x | Out-Null
    Push-Location -LiteralPath $ops
    try {
        foreach ($a in @('+x/pty_op', 'pty_op.c', '-lutil'), @('+x/cli_hq_manager.+x', 'cli_hq_manager.c')) { & $gcc -std=gnu11 -Wall -Wextra -O2 -o @a; if ($LASTEXITCODE -ne 0) { Write-Host "cli-hq: build of $($a[1]) failed"; exit 1 } }
    } finally { Pop-Location }
}

# folders of closed windows, older than a minute
foreach ($d in @(Get-Windows)) { if (-not (Get-WindowPid $d.FullName) -and $d.LastWriteTime -lt (Get-Date).AddMinutes(-1)) { Remove-Item -LiteralPath $d.FullName -Recurse -Force -ErrorAction SilentlyContinue } }

$new = [guid]::NewGuid().ToString('N').Substring(0, 8); $inst = Join-Path $root $new; $st = Join-Path $inst 'state'
New-Item -ItemType Directory -Force -Path $st, (Join-Path $inst 'ops\+x') | Out-Null
Copy-Item -LiteralPath (Join-Path $here 'cli-hq.xhtpm'), (Join-Path $here 'cli-hq.css') -Destination $inst
Copy-Item -LiteralPath $mgr, $pty -Destination (Join-Path $inst 'ops\+x')
if (-not $env:SHELL) {
    $sh = Get-Command sh.exe, git.exe -ErrorAction SilentlyContinue | Select-Object -First 1
    $env:SHELL = if ($sh) { '/bin/bash' } else { $env:ComSpec -replace '\\', '/' }
}
$page = (Join-Path $inst 'cli-hq.xhtpm') -replace '\\', '/'
$p = Start-Process -FilePath $bin -ArgumentList "`"$($house -replace '\\','/')`" `"$page`"" -WorkingDirectory $house -PassThru -RedirectStandardOutput (Join-Path $st 'launch.log') -RedirectStandardError (Join-Path $st 'launch.err')
Set-Content -LiteralPath (Join-Path $st 'renderer.pid') -Value $p.Id -Encoding ascii
try { $p.PriorityClass = 'BelowNormal' } catch { }
Start-Sleep -Seconds 1
if ($p.HasExited) { Write-Host "cli-hq: FAILED to launch, see $st\launch.err"; exit 1 }
Write-Host "cli-hq $new launched (window process $($p.Id), folder instances\$new)"
