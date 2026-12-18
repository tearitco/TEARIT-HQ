# button.ps1 - Windows launcher for $.crypts (parity with button.sh)
# Usage:
#   powershell -ExecutionPolicy Bypass -File .\button.ps1 <action>
# Actions: run|r|start|restart | on | off | status | compile|c|build | check | help
#
# ASCII only (no smart quotes / em-dashes).
# Does not hang on Get-Process.Path — kill uses ProcessName + taskkill.

param(
    [Parameter(Position = 0)]
    [string]$Action = "help"
)

$ErrorActionPreference = "Continue"
$SCRIPT_DIR = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location -LiteralPath $SCRIPT_DIR

$MSYS_BIN = "C:\msys64\mingw64\bin"
if (Test-Path $MSYS_BIN) {
    if ($env:Path -notlike "*$MSYS_BIN*") {
        $env:Path = "$MSYS_BIN;$env:Path"
    }
}

$PDL = Join-Path $SCRIPT_DIR "autostart.pdl"
$BIN_DIR = Join-Path $SCRIPT_DIR "ops\+x"
$BIN = Join-Path $BIN_DIR "crypt_autostart.+x"
$BIN_EXE = Join-Path $BIN_DIR "crypt_autostart.+x.exe"
$SRC = Join-Path $SCRIPT_DIR "ops\crypt_autostart.c"
$HOUSE = Split-Path -Parent $SCRIPT_DIR

# Linux house dirs are named "_.monads", "_.livedesk-taskbar", ...
# Windows forbids "*" in a path component; this checkout uses "_.monads", ...
# Alias at resolve time so PDL/Linux spelling can stay "*.foo".
function ConvertTo-WinHousePath {
    param([string]$Path)
    if ([string]::IsNullOrEmpty($Path)) { return $Path }
    $parts = $Path -split '[\\/]+'
    $aliased = foreach ($p in $parts) {
        if ($p.Length -ge 2 -and $p[0] -eq [char]'*' -and $p[1] -eq [char]'.') {
            '_' + $p.Substring(1)
        } else {
            $p
        }
    }
    $arr = @($aliased)
    if ($arr.Count -eq 0) { return $Path }
    if ($arr[0] -match '^[A-Za-z]:$') {
        if ($arr.Count -eq 1) { return ($arr[0] + '\') }
        return ($arr[0] + '\' + ($arr[1..($arr.Count - 1)] -join '\'))
    }
    return ($arr -join '\')
}

function Get-CryptBin {
    $plain = Join-Path $BIN_DIR "crypt_autostart.exe"
    if (Test-Path -LiteralPath $plain) { return $plain }
    if (Test-Path -LiteralPath $BIN_EXE) { return $BIN_EXE }
    if (Test-Path -LiteralPath $BIN) { return $BIN }
    return $null
}

function Invoke-CompileCrypt {
    if (-not (Test-Path -LiteralPath $BIN_DIR)) {
        New-Item -ItemType Directory -LiteralPath $BIN_DIR -Force | Out-Null
    }
    # Windows: plain .exe (ld rejects ".+x" under emoji house paths)
    $out = "crypt_autostart.exe"
    Write-Host "gcc crypt_autostart.c -> ops/+x/$out"
    Push-Location -LiteralPath $BIN_DIR
    try {
        & gcc -Wall -O2 -mwindows -o $out "..\crypt_autostart.c"
        if ($LASTEXITCODE -ne 0) {
            Write-Host "FAIL crypt_autostart"
            return $LASTEXITCODE
        }
    } finally {
        Pop-Location
    }
    Write-Host "OK crypt_autostart"

    # Desktop starter (parity with ops/livedesk-start-button.c on Linux)
    $srcBtn = Join-Path $SCRIPT_DIR "ops\livedesk-start-button.c"
    if (Test-Path -LiteralPath $srcBtn) {
        Write-Host "gcc livedesk-start-button.c -> ops/+x/livedesk-start-button.exe"
        Push-Location -LiteralPath $BIN_DIR
        try {
            & gcc -Wall -O2 -mwindows -o "livedesk-start-button.exe" "..\livedesk-start-button.c"
            if ($LASTEXITCODE -ne 0) { Write-Host "FAIL livedesk-start-button" }
            else { Write-Host "OK livedesk-start-button" }
        } finally { Pop-Location }
    }
    return 0
}

function Invoke-InstallDesktop {
    $exe = Join-Path $BIN_DIR "livedesk-start-button.exe"
    if (-not (Test-Path -LiteralPath $exe)) {
        $null = Invoke-CompileCrypt
    }
    if (-not (Test-Path -LiteralPath $exe)) {
        Write-Host "FAIL: no livedesk-start-button.exe"
        return 1
    }
    $desk = [Environment]::GetFolderPath("Desktop")
    $dest = Join-Path $desk "livedesk-start-button.exe"
    $side = Join-Path $desk "livedesk-house-root.txt"
    Copy-Item -LiteralPath $exe -Destination $dest -Force
    $utf8 = New-Object System.Text.UTF8Encoding $false
    [System.IO.File]::WriteAllText($side, $HOUSE, $utf8)
    Write-Host "installed: $dest"
    Write-Host "house sidecar: $side"
    Write-Host "Double-click livedesk-start-button.exe on the Desktop to start the strip."
    return 0
}

function Test-ExeLocked([string]$Path) {
    # Windows holds an exclusive lock on a running .exe, so ld.exe cannot
    # overwrite it and dies with "cannot open output file: Permission denied".
    # Detect that up front so we can say so plainly instead of printing a
    # linker error that looks like a toolchain problem.
    if (-not (Test-Path -LiteralPath $Path)) { return $false }
    try {
        $fs = [System.IO.File]::Open($Path, 'Open', 'Write', 'None')
        $fs.Close()
        return $false
    } catch { return $true }
}

function Write-LockedAdvice([string]$What) {
    Write-Host "SKIP $What - locked by the running desktop."
    Write-Host "     Windows will not let a linker overwrite a live .exe. Stop the strip"
    Write-Host "     first, then re-run compile:"
    Write-Host "         .\button.ps1 kill      # stop strip/parser/manager by name"
    Write-Host "         .\button.ps1 compile  # then rebuild"
}

function Invoke-CompileKhtpm {
    # REAL WIN FIX 2026-12-18: delegate to the canonical Dec-14 build
    # script. The legacy body that used to live here built the RETIRED
    # strip_parser/rgb stack, omitted the manager's 8MB stack
    # reservation (0xC00000FD on spawn), and never built
    # khtpm_core_render.exe / khtpm_entity.exe at all - so
    # "compile" could never reproduce the running desk. One build
    # script owns this now (WIN-COMPAT-RULE: button.ps1 launches and
    # builds, it does not own design logic).
    $build = ConvertTo-WinHousePath (Join-Path $HOUSE "_.monads\_.livedesk-taskbar\ops\build_khtpm_strip_win.ps1")
    if (-not (Test-Path -LiteralPath $build)) {
        Write-Host "MISS build_khtpm_strip_win.ps1 at $build"
        return 1
    }
    Write-Host "delegating to build_khtpm_strip_win.ps1"
    & powershell -NoProfile -ExecutionPolicy Bypass -File $build
    if ($null -eq $LASTEXITCODE) { return 0 }
    return $LASTEXITCODE
}

function Invoke-KillLivedesk {
    Write-Host "Stopping KHTPM processes (name-only)..."
    # REAL WIN FIX 2026-12-18: current-stack process names added
    # (2026-12-14 Dec stack) - the old list could not stop the
    # running renderer/entities at all. Retired names kept for
    # stale-stack cleanup.
    $names = @("khtpm_core_render", "khtpm_entity", "swatch_picker_manager",
               "taskbar_settings_projector", "stats_hq_manager", "prisc+x",
               "khtpm_events_hq_manager", "evhq_projector",
               "tp_desktop_window", "tp_desktop_window_rgb", "tp_taskbar",
               "khtpm_strip_parser", "khtpm_taskbar_manager_main", "crypt_autostart",
               "tp_desktop_window.+x", "tp_taskbar.+x", "crypt_autostart.+x")
    foreach ($n in $names) {
        Get-Process -ErrorAction SilentlyContinue |
            Where-Object { $_.ProcessName -eq $n -or $_.ProcessName -like "$n*" } |
            ForEach-Object {
                try { Stop-Process -Id $_.Id -Force -ErrorAction Stop } catch { }
            }
        & taskkill /F /IM "$n.exe" 2>$null | Out-Null
        & taskkill /F /IM $n 2>$null | Out-Null
    }
    Write-Host "done"
}

function Set-AutostartEnabled([int]$On) {
    if (-not (Test-Path -LiteralPath $PDL)) {
        Write-Host "MISSING $PDL"
        return 1
    }
    $lines = Get-Content -LiteralPath $PDL
    $out = foreach ($line in $lines) {
        if ($line -match '^\s*STATE\s*\|\s*enabled\s*\|') {
            if ($On -eq 1) {
                ($line -replace '\|\s*[01]\s*$', '| 1')
            } else {
                ($line -replace '\|\s*[01]\s*$', '| 0')
            }
        } else {
            $line
        }
    }
    $out | Set-Content -LiteralPath $PDL -Encoding utf8
    if ($On -eq 1) { Write-Host "autostart: ON" } else { Write-Host "autostart: OFF" }
    return 0
}

function Invoke-Run {
    Write-Host "=== $.crypts Windows launcher ===" -ForegroundColor Cyan
    Write-Host "[1/3] Ensure crypt_autostart binary..."
    $bin = Get-CryptBin
    if (-not $bin) {
        $rc = Invoke-CompileCrypt
        if ($rc -ne 0) { exit $rc }
        $bin = Get-CryptBin
    }
    if (-not $bin) {
        Write-Host "FAIL: no crypt_autostart binary after compile"
        exit 1
    }

    Write-Host "[2/3] Ensure KHTPM Win bins (if missing)..."
    # REAL WIN FIX 2026-12-18: current-stack trio (the retired
    # strip_parser check could never trigger the right build).
    $tbRender = ConvertTo-WinHousePath (Join-Path $HOUSE "_.monads\_.livedesk-taskbar\ops\+x\khtpm_core_render.exe")
    $tbMgr = ConvertTo-WinHousePath (Join-Path $HOUSE "_.monads\_.livedesk-taskbar\ops\+x\khtpm_taskbar_manager_main.exe")
    $tbEnt = ConvertTo-WinHousePath (Join-Path $HOUSE "_.monads\_.livedesk-taskbar\ops\+x\khtpm_entity.exe")
    $needK = -not (Test-Path -LiteralPath $tbRender) -or -not (Test-Path -LiteralPath $tbMgr) -or -not (Test-Path -LiteralPath $tbEnt)
    if ($needK) {
        $null = Invoke-CompileKhtpm
    } else {
        Write-Host "  KHTPM bins present"
    }

    # REAL WIN FIX 2026-12-18: run via win-start-livedesk.ps1 (the
    # proven Start-Process path: run_khtpm_strip_win.ps1 boot +
    # pdl replay skipping retired leaves). crypt_autostart.exe
    # replays the .sh tool-bar row, which cannot start the Win
    # strip - fallback only when the starter is missing.
    $winStart = Join-Path $SCRIPT_DIR "win-start-livedesk.ps1"
    if (Test-Path -LiteralPath $winStart) {
        Write-Host "[3/3] Run win-start-livedesk.ps1"
        & powershell -NoProfile -ExecutionPolicy Bypass -File $winStart
        $rc = $LASTEXITCODE
        if ($null -eq $rc) { $rc = 0 }
        Write-Host "win-start-livedesk exit=$rc"
        return $rc
    }
    Write-Host "[3/3] Run crypt_autostart (CWD=house, relative pdl)"
    Push-Location -LiteralPath $HOUSE
    try {
        $relPdl = "$.crypts\autostart.pdl"
        & $bin $relPdl
        $rc = $LASTEXITCODE
    } finally {
        Pop-Location
    }
    if ($null -eq $rc) { $rc = 0 }
    Write-Host "crypt_autostart exit=$rc"
    return $rc
}

$act = $Action.ToLowerInvariant()

if ($act -eq "run" -or $act -eq "r" -or $act -eq "start" -or $act -eq "restart") {
    exit (Invoke-Run)
}
elseif ($act -eq "on") {
    exit (Set-AutostartEnabled 1)
}
elseif ($act -eq "off") {
    exit (Set-AutostartEnabled 0)
}
elseif ($act -eq "status") {
    if (Test-Path -LiteralPath $PDL) {
        Select-String -LiteralPath $PDL -Pattern "enabled" | ForEach-Object { $_.Line }
    } else {
        Write-Host "MISSING $PDL"
        exit 1
    }
    exit 0
}
elseif ($act -eq "compile" -or $act -eq "c" -or $act -eq "build") {
    $rc = Invoke-CompileCrypt
    $rc2 = Invoke-CompileKhtpm
    if ($rc -ne 0) { exit $rc }
    if ($rc2 -ne 0) { exit $rc2 }
    exit 0
}
elseif ($act -eq "check") {
    $bin = Get-CryptBin
    if ($bin) { Write-Host "OK $bin" } else { Write-Host "MISSING crypt_autostart" }
    if (Test-Path -LiteralPath $PDL) { Write-Host "OK $PDL" } else { Write-Host "MISSING $PDL" }
    $tb = ConvertTo-WinHousePath (Join-Path $HOUSE "_.monads\_.livedesk-taskbar\ops\+x")
    # REAL WIN FIX 2026-12-18: current-stack trio (strip_parser retired)
    Get-ChildItem -LiteralPath $tb -Filter "khtpm_core_render.exe" -ErrorAction SilentlyContinue |
        ForEach-Object { Write-Host "OK $($_.FullName)" }
    Get-ChildItem -LiteralPath $tb -Filter "khtpm_entity.exe" -ErrorAction SilentlyContinue |
        ForEach-Object { Write-Host "OK $($_.FullName)" }
    Get-ChildItem -LiteralPath $tb -Filter "khtpm_taskbar_manager_main*" -ErrorAction SilentlyContinue |
        ForEach-Object { Write-Host "OK $($_.FullName)" }
    exit 0
}
elseif ($act -eq "kill") {
    Invoke-KillLivedesk
    exit 0
}
elseif ($act -eq "install-xdg") {
    Write-Host "install-xdg is Linux-only. On Windows: .\button.ps1 install-desktop"
    exit 0
}
elseif ($act -eq "install-desktop") {
    exit (Invoke-InstallDesktop)
}
else {
    Write-Host @'
$.crypts — house-wide autostart control (Windows)

  .\button.ps1 run            # quit livedesk, then launch autostart.pdl
  .\button.ps1 restart        # same as run
  .\button.ps1 on | off       # toggle STATE|enabled in autostart.pdl
  .\button.ps1 status         # show enabled state
  .\button.ps1 compile         # rebuild crypt_autostart + strip + desktop starter
  .\button.ps1 check           # verify binary + pdl + KHTPM bins
  .\button.ps1 kill            # stop strip/parser/manager by name
  .\button.ps1 install-desktop # copy livedesk-start-button.exe to the Desktop

Linux: sh button.sh ...
PDL paths must be house-relative (see !.linux-absolute-FIXME-a6.txt).
'@
    exit 0
}
