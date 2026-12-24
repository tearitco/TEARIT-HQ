# button.ps1 - rpg-edit-hq Windows launcher (parity with board/button.sh +
# piececraft-hq/open_pchq_board.sh, the parts that run on Windows today).
# Actions: run (default) | check | kill | help
#
# REAL WIN ADD 2026-12-18 (session 6): until now the top-bar toys menu could
# not start rpg-edit-hq on Windows at all (toy.pdl -> button.sh, and the
# manager's Windows toy handler rewrites that to button.ps1, which did not
# exist). This launcher mirrors open_board.sh's shape with the proven
# Windows pieces: complete instance init (incl. hero_01 + generated chunks,
# which an earlier hand init missed), board-viewer widget session ensure
# (ledger-checked), single-instance board-window replace, renderer spawn
# with PCHQ_PKG set, and the CONFIRM_START_MAP / CONFIRM_SET_DESK inbox
# confirms. Host engine: piececraft-hq button.ps1 run-engine (detached
# PCHQ_ENGINE_MODE stack, added 2026-12-18 session 7) - its pc_menu_input
# drains the inbox and switches the book.
param([string]$Action = "run")
$ErrorActionPreference = "Continue"
$SCRIPT_DIR = $PSScriptRoot
$APP = $SCRIPT_DIR
$HOUSE = (Resolve-Path (Join-Path $APP "..\..")).Path
$PKG = Join-Path $HOUSE "@.apps\piececraft-hq"          # programs (shared)
$DATA = Join-Path $APP "rpg-edit-hq-pchq"               # this instance's data
$BOARD_TPL = Join-Path $APP "board\pchq-board.xhtpm"
$BV_DIR = Join-Path $HOUSE "&.widgits\board-viewer"
$OPS_DIR = Join-Path $HOUSE "_.monads\_.livedesk-taskbar\ops"
$RENDER_BIN = Join-Path $OPS_DIR "+x\khtpm_core_render.exe"

function Invoke-InstanceInit {
    $ready = Join-Path $DATA "pieces\system\.instance-ready"
    if (Test-Path -LiteralPath $ready) { Write-Host "  instance ready"; return }
    Write-Host "  initialising instance $DATA (mirrors pchq_instance_init.sh)..."
    foreach ($d in @("pieces\system\maps","pieces\system\chunks","pieces\system\widget_cmds",
                     "pieces\sessions","pieces\apps\player_app","pieces\display","pieces\keyboard","data","state")) {
        New-Item -ItemType Directory -Force -Path (Join-Path $DATA $d) | Out-Null
    }
    foreach ($p in @("hero_01","xelector_01","sun_01","moon_01","world_01")) {
        $src = Join-Path $PKG "pieces\$p"; $dst = Join-Path $DATA "pieces\$p"
        if ((Test-Path -LiteralPath $src) -and -not (Test-Path -LiteralPath $dst)) {
            Copy-Item -LiteralPath $src -Destination $dst -Recurse -Force
        }
    }
    # generated chunks: template ships chunk_0_0 (32 z-files); without them
    # resolve_board_path finds no board file and the selector never moves.
    $csrc = Join-Path $PKG "pieces\system\chunks\chunk_0_0"
    $cdst = Join-Path $DATA "pieces\system\chunks\chunk_0_0"
    if ((Test-Path -LiteralPath $csrc) -and -not (Test-Path -LiteralPath $cdst)) {
        Copy-Item -LiteralPath $csrc -Destination $cdst -Recurse -Force
    }
    $reg = Join-Path $DATA "pieces\registry"
    if ((Test-Path -LiteralPath (Join-Path $PKG "pieces\registry")) -and -not (Test-Path -LiteralPath $reg)) {
        Copy-Item -LiteralPath (Join-Path $PKG "pieces\registry") -Destination $reg -Recurse -Force
    }
    # rpg-edit instance: the xelector must not remember hero_01 (its own
    # possession model owns the hero) - same clear pchq_instance_init does
    # under PCHQ_NO_HERO=1.
    $xe = Join-Path $DATA "pieces\xelector_01\state.txt"
    if (Test-Path -LiteralPath $xe) {
        $txt = Get-Content -LiteralPath $xe -Raw
        $txt = $txt -replace 'last_possessed_id=hero_01','last_possessed_id=none' -replace 'possessed_id=hero_01','possessed_id=none'
        [System.IO.File]::WriteAllText($xe, $txt, (New-Object System.Text.UTF8Encoding $false))
    }
    # system config files (never pid/session pointers), never overwrite
    Get-ChildItem -LiteralPath (Join-Path $PKG "pieces\system") -File -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -notmatch '\.pid$' -and $_.Name -notin @("session_dir.txt","house_root.txt","locations.pdl","board_widget_bridge.txt",".engine-start.lock") } |
        ForEach-Object {
            $dst = Join-Path $DATA "pieces\system\$($_.Name)"
            if (-not (Test-Path -LiteralPath $dst)) { Copy-Item -LiteralPath $_.FullName -Destination $dst -Force }
        }
    foreach ($f in @("pieces\system\widget_cmds\inbox.txt","pieces\keyboard\history.txt")) {
        $fp = Join-Path $DATA $f
        if (-not (Test-Path -LiteralPath $fp)) { New-Item -ItemType File -Path $fp -Force | Out-Null }
    }
    $body = "instance=rpg-edit-hq-pchq`ncreated=$(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')`n"
    [System.IO.File]::WriteAllText($ready, $body, (New-Object System.Text.UTF8Encoding $false))
    Write-Host "  instance initialised"
}

function Get-BvSessionRow {
    # ledger_peers row for this instance, or $null. PRISC_PROJECT_ROOT must be
    # the DATA root (the projector's host_root), same as find_board_session.
    $peers = Join-Path $BV_DIR "ops\+x\ledger_peers.exe"
    if (-not (Test-Path -LiteralPath $peers)) { return $null }
    $env:PRISC_PROJECT_ROOT = $DATA
    $out = & $peers widget 2>$null
    foreach ($line in $out) {
        if ($line -match '\|board-viewer:rpg-edit-hq-pchq\|(\d+)\s*$') {
            $pidv = [int]$Matches[1]
            if (-not (Get-Process -Id $pidv -ErrorAction SilentlyContinue)) { continue }
            # A live launcher pid is not a live ENGINE (proven live
            # 2026-12-19: pal ended by loop_guard during a window-replace
            # gap, launcher+ledger still reported ONLINE, board frozen
            # with no pal). Require the session's prisc VM itself, by
            # ExecutablePath under the ledger's session dir - same check
            # as open_pchq_board.sh engine_up().
            $sessDir = ($line -split '\|')[0].Trim()
            # CIM reports 8.3 SHORT paths for processes started via staged
            # short-path exes (board-viewer Invoke-HouseBin), so match the
            # short form of the session dir too (proven live 2026-12-19:
            # long-form match never fired, launcher re-waited full 30s).
            $sessShort = $sessDir
            try {
                $fso = New-Object -ComObject Scripting.FileSystemObject
                if (Test-Path -LiteralPath $sessDir) { $sessShort = $fso.GetFolder($sessDir).ShortPath }
            } catch {}
            $palAlive = Get-CimInstance Win32_Process -Filter "Name LIKE 'prisc+x%'" -ErrorAction SilentlyContinue |
                Where-Object { $_.ExecutablePath -like "*$sessDir\system\prisc+x*" -or $_.ExecutablePath -like "*$sessShort\system\prisc+x*" }
            if ($palAlive) { return $line }
            Write-Host "  bv session $sessDir registered but its pal is dead - treating as not live"
        }
    }
    return $null
}

function Invoke-EnsureEngine {
    # Host engine loop (piececraft session: orchestrator + its prisc/parser
    # stack + pc_menu_input inbox drain). Detached engine mode mirrors
    # open_pchq_board.sh start_engine (PCHQ_ENGINE_MODE=1 + PCHQ_PKG=DATA).
    # Dedup: session_dir.txt written by engine mode + a live session prisc.
    $sdFile = Join-Path $DATA "pieces\system\session_dir.txt"
    if (Test-Path -LiteralPath $sdFile) {
        $sd = (Get-Content -LiteralPath $sdFile -Raw).Trim()
        # ExecutablePath of session processes is <session>\system\*.exe
        # (junctions unresolved) - match the SESSION path, not the program
        # dir. The program-dir match spawned duplicate engines live
        # 2026-12-19 (three stacks, one DATA root). engine.pid (launcher
        # pid, written below) is the second signal, same as Linux.
        $alivePrisc = Get-CimInstance Win32_Process -Filter "Name LIKE 'prisc+x%'" -ErrorAction SilentlyContinue |
            Where-Object { $_.ExecutablePath -like "*$sd\system\prisc+x*" }
        if ($sd -and (Test-Path -LiteralPath $sd) -and $alivePrisc) {
            Write-Host "  host engine already live (session=$sd)"
            return $true
        }
    }
    Write-Host "  starting host engine (piececraft run-engine, detached)..."
    $pcBtn = Join-Path $PKG "button.ps1"
    $env:PCHQ_ENGINE_MODE = "1"
    $env:PCHQ_PKG = $DATA
    $p = Start-Process powershell -ArgumentList '-NoProfile','-ExecutionPolicy','Bypass','-File',$pcBtn,'run-engine' `
        -WorkingDirectory $PKG -WindowStyle Hidden -PassThru
    Write-Host "  engine launcher pid=$($p.Id)"
    Set-Content -LiteralPath (Join-Path $DATA "pieces\system\engine.pid") -Value $p.Id -Encoding ascii
    for ($i = 0; $i -lt 15; $i++) {
        Start-Sleep -Seconds 2
        if (Test-Path -LiteralPath $sdFile) { return $true }
    }
    Write-Warning "  engine session_dir.txt did not appear in ~30s (see piececraft session orchestrator.log)"
    return $false
}

function Invoke-Export3d {
    # open_board.sh step 1: export the rooms as maps/rpg-edit-hq (the book
    # pc_generate_chunk loads). Best-effort: a missing/failed export leaves
    # the previous maps in place and the confirms still go out.
    $exe = Join-Path $APP "ops\+x\rpg_edit_hq.exe"
    if (-not (Test-Path -LiteralPath $exe)) {
        Write-Warning "  export3d skipped: $exe missing (build rpg_edit_hq for Windows first)"
        return
    }
    $env:PCHQ_PKG = $DATA
    Push-Location -LiteralPath $APP
    try {
        $out = & $exe export3d 2>&1 | Select-Object -First 3
        if ($out) { Write-Host "  export3d: $out" }
        if ($LASTEXITCODE -ne 0) { Write-Warning "  export3d exited $LASTEXITCODE (continuing with existing maps)" }
    } finally { Pop-Location }
}

function Invoke-EnsureDaemon {
    # The ONE editor daemon (walks pets, chat, clock, writes state/ui.txt):
    # resident form `rpg_edit_hq <house> <app>`. Detached hidden; dedup by
    # process name. Fork-stubbed verb paths (hai_op apply etc.) stay inert
    # on Windows - the loop itself is file/stat driven.
    $alive = Get-Process -Name "rpg_edit_hq" -ErrorAction SilentlyContinue
    if ($alive) { Write-Host "  editor daemon already live pid=$($alive[0].Id)"; return }
    $exe = Join-Path $APP "ops\+x\rpg_edit_hq.exe"
    if (-not (Test-Path -LiteralPath $exe)) { Write-Warning "  daemon skipped: $exe missing"; return }
    $p = Start-Process -FilePath $exe -ArgumentList @($HOUSE, $APP) -WorkingDirectory $APP -WindowStyle Hidden -PassThru
    Write-Host "  editor daemon pid=$($p.Id)"
    Start-Sleep -Seconds 3
    if ($p.HasExited) { Write-Warning "  editor daemon exited immediately (code=$($p.ExitCode))" }
}

# Which book page to open (2026-12-24; twin of open_board.sh + ops/edit_last.sh): the page this editor had open (its own world_01/state.txt) is kept in state/last_book.txt, a page that
# no longer exists is refused, and the demo page is the fallback. Before, this launcher always opened the demo, so a restored window showed the wrong page.
function Read-Key([string]$File, [string]$Key) {
    if (-not (Test-Path -LiteralPath $File)) { return "" }
    foreach ($l in [System.IO.File]::ReadAllLines($File)) { if ($l.StartsWith("$Key=", [StringComparison]::Ordinal)) { return $l.Substring($Key.Length + 1) } }
    return ""
}
function Test-BookPage([string]$Book, [string]$Page) {
    if ($Book -cnotmatch '\A[A-Za-z0-9_-]{1,48}\z' -or $Page -cnotmatch '\A[A-Za-z0-9_-]{1,48}\z') { return $false }
    $rooms = Join-Path $HOUSE "@.apps\$Book\rooms.pdl"
    if (Test-Path -LiteralPath $rooms) {
        foreach ($l in [System.IO.File]::ReadAllLines($rooms)) { $f = $l.Split('|'); if ($f.Count -gt 1 -and $f[0] -cmatch '^ROOM\s*$' -and $f[1].Trim() -ceq $Page) { return $true } }
    }
    $dir = Join-Path $DATA "pieces\system\maps\$Book"
    $bpo = Join-Path $HOUSE "&.widgits\_shared-lib\ops\+x\book_path_op.exe"
    if (Test-Path -LiteralPath $bpo) { $d = & $bpo ($DATA -replace '\\','/') ($HOUSE -replace '\\','/') $Book 2>$null | Select-Object -First 1; if ($LASTEXITCODE -eq 0 -and $d) { $dir = $d } }
    return (Test-Path -LiteralPath (Join-Path $dir "$Page\map.txt"))
}
function Get-OpenBook {
    $last = Join-Path $APP "state\last_book.txt"; $w = Join-Path $DATA "pieces\world_01\state.txt"
    $b = Read-Key $w "map_id"; $p = Read-Key $w "desk_id"
    if (Test-BookPage $b $p) {
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $last) | Out-Null
        [System.IO.File]::WriteAllText($last, "book=$b`npage=$p`n", (New-Object System.Text.UTF8Encoding $false))
    }
    $b = Read-Key $last "book"; $p = Read-Key $last "page"
    if ((Read-Key (Join-Path $APP "state\prefs.txt") "editor_open") -eq "own" -or -not (Test-BookPage $b $p)) { $b = "rpg-edit-hq"; $p = "start" }
    return @($b, $p)
}
function Invoke-BuildMissing {
    # Each program set is built by its own Linux build script (build_sh_win.ps1) the first time it is needed.
    $runner = Join-Path $HOUSE "&.widgits\_shared-lib\ops\build_sh_win.ps1"
    foreach ($s in @(@((Join-Path $APP "ops\+x\rpg_edit_hq.exe"), $runner, (Join-Path $APP "ops\build_rpg_edit_hq.sh")),
                     @((Join-Path $PKG "ops\+x\pchq_board_projector.exe"), $runner, (Join-Path $PKG "ops\build_pchq_board_projector.sh")),
                     @((Join-Path $BV_DIR "ops\+x\bv_render_3d.exe"), (Join-Path $BV_DIR "scripts\build.ps1"), ""),
                     @((Join-Path $PKG "ops\+x\pc_menu_input.exe"), (Join-Path $PKG "scripts\build.ps1"), ""))) {
        if (Test-Path -LiteralPath $s[0]) { continue }
        if ($s[2]) { $o = & powershell -NoProfile -ExecutionPolicy Bypass -File $s[1] $s[2] 2>&1 } else { $o = & powershell -NoProfile -ExecutionPolicy Bypass -File $s[1] 2>&1 }
        Write-Host "  built: $($o | Select-Object -Last 1)"
    }
}

function Invoke-Run {
    Write-Host "=== rpg-edit-hq Windows launcher ===" -ForegroundColor Cyan
    if (-not (Test-Path -LiteralPath $RENDER_BIN)) { Write-Error "MISSING $RENDER_BIN (build the strip first)"; return 1 }
    if (-not (Test-Path -LiteralPath $BOARD_TPL)) { Write-Error "MISSING $BOARD_TPL"; return 1 }
    Invoke-BuildMissing
    Invoke-InstanceInit
    $open = Get-OpenBook; $book = $open[0]; $page = $open[1]      # read before the engine starts: it may write its own page
    Invoke-Export3d
    [void](Invoke-EnsureEngine)

    # board-viewer engine session (once): ledger-checked, detached like
    # open_pchq_board.sh's start_engine (a job-hosted session dies with it).
    if (-not (Get-BvSessionRow)) {
        Write-Host "  starting board-viewer widget for rpg-edit-hq-pchq..."
        $bvBtn = Join-Path $BV_DIR "button.ps1"
        Start-Process powershell -ArgumentList '-NoProfile','-ExecutionPolicy','Bypass','-File',$bvBtn,'run-widget',$DATA `
            -WorkingDirectory $BV_DIR -WindowStyle Hidden | Out-Null
        $ok = $false
        for ($i = 0; $i -lt 45; $i++) {
            Start-Sleep -Seconds 2
            if (Get-BvSessionRow) { $ok = $true; break }
        }
        if (-not $ok) { Write-Warning "  widget session did not register in ~90s - opening window anyway (projector will show loading until it does)" }
    } else {
        Write-Host "  board-viewer session already live"
    }

    Invoke-EnsureDaemon

    # single-instance replace: this template's renderer + its projector.
    $tplWin = $BOARD_TPL -replace '\\', '\'
    Get-CimInstance Win32_Process -Filter "Name='khtpm_core_render.exe'" -ErrorAction SilentlyContinue |
        Where-Object { $_.CommandLine -like "*$tplWin*" } |
        ForEach-Object { Write-Host "  replacing board window pid=$($_.ProcessId)"; Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
    Get-Process -Name pchq_board_projector -ErrorAction SilentlyContinue |
        ForEach-Object { Stop-Process -Id $_.Id -Force -ErrorAction SilentlyContinue }
    Start-Sleep -Seconds 1

    # spawn the window with PCHQ_PKG set (open_board.sh exports it; PS 5.1
    # Start-Process has no -Environment, so use ProcessStartInfo).
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $RENDER_BIN
    $psi.Arguments = "`"$HOUSE`" `"$BOARD_TPL`""
    $psi.WorkingDirectory = $HOUSE
    $psi.UseShellExecute = $false
    $psi.EnvironmentVariables["PCHQ_PKG"] = ($DATA -replace '\\', '/')
    $proc = [System.Diagnostics.Process]::Start($psi)
    Write-Host "  board window pid=$($proc.Id) (PCHQ_PKG set)"
    [System.IO.File]::WriteAllText((Join-Path $DATA "pieces\system\board_window.pid"), "$($proc.Id)`n")      # the engine and viewer launchers end their stack when this window is gone
    Start-Sleep -Seconds 3

    # book confirms (open_board.sh tail): START_MAP, wait for map_id, SET_DESK.
    $inbox = Join-Path $DATA "pieces\system\widget_cmds\inbox.txt"
    Add-Content -LiteralPath $inbox -Value "CONFIRM_START_MAP:$book" -Encoding ascii
    Write-Host "  sent CONFIRM_START_MAP:$book"
    $wstate = Join-Path $DATA "pieces\world_01\state.txt"
    for ($i = 0; $i -lt 20; $i++) {
        Start-Sleep -Seconds 2
        if ((Test-Path -LiteralPath $wstate) -and ((Get-Content -LiteralPath $wstate -Raw) -match "(?m)^map_id=$book\r?$")) { break }
    }
    Add-Content -LiteralPath $inbox -Value "CONFIRM_SET_DESK:$page" -Encoding ascii
    Write-Host "  sent CONFIRM_SET_DESK:$page"
    return 0
}

function Invoke-Check {
    $rc = 0
    foreach ($b in @($RENDER_BIN, $BOARD_TPL,
                     (Join-Path $BV_DIR "ops\+x\ledger_peers.exe"),
                     (Join-Path $BV_DIR "ops\+x\bv_dispatch.exe"),
                     (Join-Path $BV_DIR "ops\+x\bv_render_3d.exe"),
                     (Join-Path $BV_DIR "ops\+x\loop_guard.exe"),
                     (Join-Path $PKG "ops\+x\pchq_board_projector.exe"))) {
        if (Test-Path -LiteralPath $b) { Write-Host "OK   $b" } else { Write-Host "MISSING $b"; $rc = 1 }
    }
    $ready = Join-Path $DATA "pieces\system\.instance-ready"
    if (Test-Path -LiteralPath $ready) { Write-Host "OK   instance ready" } else { Write-Host "MISSING instance (run first)"; $rc = 1 }
    $row = Get-BvSessionRow
    if ($row) { Write-Host "OK   bv session: $row" } else { Write-Host "MISS bv session (not started yet)" }
    return $rc
}

function Invoke-Kill {
    Get-CimInstance Win32_Process -Filter "Name='khtpm_core_render.exe'" -ErrorAction SilentlyContinue |
        Where-Object { $_.CommandLine -like "*pchq-board.xhtpm*" } |
        ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue; Write-Host "stopped board window $($_.ProcessId)" }
    Get-Process -Name pchq_board_projector -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    return 0
}

$a = $Action.ToLowerInvariant()
if ($a -in @("run","r","start")) { exit (Invoke-Run) }
elseif ($a -in @("check","verify")) { exit (Invoke-Check) }
elseif ($a -in @("kill","k","stop")) { exit (Invoke-Kill) }
else {
    Write-Host "usage: .\button.ps1 run|check|kill"
    Write-Host "  run    instance init + widget ensure + board window (PCHQ_PKG) + book confirms"
    Write-Host "  check  report bins / instance / live bv session"
    Write-Host "  kill   stop this board's window + projector (the engine and viewer end by themselves within 30 s)"
    exit 0
}
