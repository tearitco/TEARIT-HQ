# button.ps1 - Windows launcher for dsr (parity with button.sh).
#
# The taskbar's livedesk_build_toys_menu() builds this toy's row as
# livedesk:open-toy:&.hq-apps\dsr/button.sh, and ktb_hq_activate() on _WIN32
# rewrites that to button.ps1 and runs
#   powershell -NoProfile -ExecutionPolicy Bypass -File <this file> run
# Linux stays on button.sh; this file exists only because Windows has no
# sh. The logic every toy shares (find the house, find the shared
# renderer, kill this toy's own previous window, launch it detached) lives
# once in win_toy_button.ps1 next to the renderer, rather than copied here
# seventeen times.
param(
    [Parameter(Position = 0)]
    [string]$Action = "run"
)

$ErrorActionPreference = "Continue"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$house = Split-Path (Split-Path $here -Parent) -Parent
$shared = Join-Path $house "_.monads\_.livedesk-taskbar\ops\win_toy_button.ps1"
if (-not (Test-Path -LiteralPath $shared)) {
    Write-Error "missing $shared"
    exit 1
}
# WINDOWS ONLY (owner 2026-12-27): opening the desk again opens ANOTHER window, never closes the one that is open.
# This is the house way for a second window (cli-hq: each window is an instance with its own folder and state).
# The first window plays the saved game in state\. Further windows use instances\2, instances\3, ... : the lowest one
# not open, so its game is still there next time and nothing is ever deleted. button.sh (Linux) is unchanged.
if ($Action -match '^(run|r|start)$') {
    $bin = Join-Path $house "_.monads\_.livedesk-taskbar\ops\+x\khtpm_core_render.exe"
    if (-not (Test-Path -LiteralPath $bin)) { Write-Error "missing renderer: $bin"; exit 1 }
    $open = @(Get-CimInstance Win32_Process -Filter "Name='khtpm_core_render.exe'" | ForEach-Object CommandLine)
    function Test-Shown([string]$dir) { $t = Join-Path $dir "dsr.xhtpm"; return [bool]($open | Where-Object { $_ -and $_.Replace("/", "\").Contains($t) }) }
    $dir = $here; $n = 1
    while (Test-Shown $dir) { $n++; $dir = Join-Path $here "instances\$n" }
    $cmd = '"{0}" "{1}" "{2}"' -f $bin, $house, (Join-Path $dir "dsr.xhtpm")
    if ($n -gt 1) {
        New-Item -ItemType Directory -Force (Join-Path $dir "state"), (Join-Path $dir "ops\+x"), (Join-Path $dir "companies") | Out-Null
        foreach ($f in "dsr.xhtpm", "dsr.css", "companies.pdl", "help.pdl") { Copy-Item -LiteralPath (Join-Path $here $f) -Destination $dir -Force }
        Copy-Item -Path (Join-Path $here "companies\*") -Destination (Join-Path $dir "companies") -Recurse -Force
        foreach ($f in "dsr_op.exe", "dsr_op.+x") { Copy-Item -LiteralPath (Join-Path $here "ops\+x\$f") -Destination (Join-Path $dir "ops\+x") -Force }
        Copy-Item -LiteralPath (Join-Path $house "&.widgits\livedesk-clock\ops\+x\lc_clock.+x") -Destination $dir -Force
        # set down and to the right so it does not hide the window already there
        Set-Content -LiteralPath (Join-Path $dir "window_pos.txt") -Value ("{0} {1}" -f (80 + 60 * ($n - 1)), (96 + 40 * ($n - 1)))
        $cmd += ' "{0}"' -f $dir
    }
    $r = Invoke-CimMethod -ClassName Win32_Process -MethodName Create -Arguments @{ CommandLine = $cmd; CurrentDirectory = $house }
    if ($r.ReturnValue -ne 0) { Write-Error "Win32_Process.Create returned $($r.ReturnValue)"; exit 1 }
    Start-Sleep -Milliseconds 800
    if (-not (Get-Process -Id $r.ProcessId -ErrorAction SilentlyContinue)) { Write-Error "dsr: the window did not stay open"; exit 1 }
    Write-Host ("dsr launched (PID {0}, window {1})" -f $r.ProcessId, $n)
    exit 0
}
& $shared $here $Action
exit $LASTEXITCODE
