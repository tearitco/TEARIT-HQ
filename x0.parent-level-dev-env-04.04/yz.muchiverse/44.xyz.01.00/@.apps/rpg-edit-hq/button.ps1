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

function Get-Sh {
    foreach ($p in @("$env:ProgramFiles\Git\usr\bin\sh.exe", "$env:LOCALAPPDATA\Programs\Git\usr\bin\sh.exe")) { if (Test-Path -LiteralPath $p) { return $p } }
    $c = Get-Command sh.exe -ErrorAction SilentlyContinue; if ($c) { return $c.Source }
    return ""
}
function Invoke-InstanceInit {
    # The Linux script itself, on every open as open_board.sh does (it never overwrites a file). PCHQ_NO_HERO=1: this editor has its own characters, no hero_01 placeholder.
    $sh = Get-Sh
    if (-not $sh) { Write-Warning "  Git for Windows (sh.exe) not found: the instance folder is not prepared"; return }
    $env:PCHQ_NO_HERO = "1"; $old = $env:PATH; $env:PATH = (Split-Path -Parent $sh) + ";" + $env:PATH
    $o = & $sh (($PKG -replace '\\','/') + "/ops/pchq_instance_init.sh") ($DATA -replace '\\','/') 2>&1; $env:PATH = $old
    Write-Host "  $($o | Select-Object -Last 1)"
    $sys = Join-Path $DATA "pieces\system"; $enc = New-Object System.Text.UTF8Encoding $false
    # the game letter keys of the books played here (gamekeys.pdl), one row per key code that is missing
    $kb = Join-Path $sys "keybinds.pdl"; $gk = Join-Path $APP "gamekeys.pdl"
    if ((Test-Path -LiteralPath $kb) -and (Test-Path -LiteralPath $gk)) {
        $code = { param($l) (($l.Split('|')[2]) -replace '#.*', '').Trim() }
        $have = @([System.IO.File]::ReadAllLines($kb) | Where-Object { $_ -clike 'GAMEKEY*' -and $_.Split('|').Count -gt 2 } | ForEach-Object { & $code $_ })
        $add = @([System.IO.File]::ReadAllLines($gk) | Where-Object { $_ -clike 'GAMEKEY*' -and $_.Split('|').Count -gt 2 -and $have -notcontains (& $code $_) })
        if ($add.Count) { [System.IO.File]::AppendAllText($kb, ($add -join "`n") + "`n", $enc) }
    }
    # AIM (D147): crosshair in first person, seeded only when the line is missing
    $ac = Join-Path $sys "arrow_config.txt"
    if ((Test-Path -LiteralPath $ac) -and -not ([System.IO.File]::ReadAllLines($ac) -cmatch '^aim=')) { [System.IO.File]::AppendAllText($ac, "# AIM (D147): crosshair + aim.txt in first person (aim=0 = off)`naim=1`naim_reach=4`n", $enc) }
}

# A second window (as open_board.sh): while an editor window is open, the next open gets its own data folder instances\<time>-<pid> and its own board folder, and kills nothing.
function Get-EditorWindows {
    Get-CimInstance Win32_Process -Filter "Name='khtpm_core_render.exe'" -ErrorAction SilentlyContinue |
        Where-Object { $_.CommandLine -like "*rpg-edit-hq*pchq-board.xhtpm*" }
}
function New-ExtraBoard {
    $script:DATA = Join-Path $APP "instances\$([DateTimeOffset]::Now.ToUnixTimeSeconds())-$PID"
    $script:BD = Join-Path $script:DATA "board"
    New-Item -ItemType Directory -Force -Path (Join-Path $script:BD "state") | Out-Null
    $here = Join-Path $APP "board"
    foreach ($f in @("pchq-board.css","page_hooks.pdl","side_style.pdl","layout_runtime_keys.txt")) { if (Test-Path -LiteralPath "$here\$f") { Copy-Item -LiteralPath "$here\$f" -Destination "$($script:BD)\$f" } }
    # vars= (the window line): state/ui.txt and state/pchq/ui.txt stay per window, the rest point back at the shared files (relative, so a path with spaces stays one token)
    $lines = [System.IO.File]::ReadAllLines($BOARD_TPL)
    for ($i = 0; $i -lt $lines.Count; $i++) {
        if ($lines[$i].StartsWith("<window ")) { $lines[$i] = $lines[$i].Replace("../state/", "../../../state/").Replace(" state/prefs_ui.txt", " ../../../board/state/prefs_ui.txt").Replace(" state/ctx.txt", " ../../../board/state/ctx.txt").Replace(" gm_defaults.txt", " ../../../board/gm_defaults.txt") }
    }
    [System.IO.File]::WriteAllLines("$($script:BD)\pchq-board.xhtpm", $lines, (New-Object System.Text.UTF8Encoding $false))
    $script:BOARD_TPL = "$($script:BD)\pchq-board.xhtpm"
}
# Per window: the sidebar switches, and which feed the window reads (open_board.sh)
function Set-BoardState {
    $st = Join-Path $script:BD "state"; New-Item -ItemType Directory -Force -Path $st | Out-Null
    $enc = New-Object System.Text.UTF8Encoding $false
    if (-not (Test-Path -LiteralPath "$st\sides.txt")) { [System.IO.File]::WriteAllText("$st\sides.txt", "side_left=`nside_right=1`n", $enc) }
    $a = $APP -replace '\\','/'; $d = $script:DATA -replace '\\','/'; $b = $script:BD -replace '\\','/'
    [System.IO.File]::WriteAllText("$st\feed_sync.pdl", "FEEDS | $a/state/feeds`nSHARED | $a/state`nWORLD | $d/pieces/world_01/state.txt`nPICK | chat_ui.txt | $a/state/ui_chat_%v.txt | $a/state/flag_chatmode.txt | $b/state/flag_chatmode.txt | edit`n", $enc)
}
# The game pad (open_board.sh): one daemon per house, always started (it waits for a pad). Each window lists it, and wait_owner_win.ps1 ends it when the last editor window is gone.
function Invoke-EnsureJoystick {
    $exe = Join-Path $OPS_DIR "+x\khtpm_joystick_daemon.exe"
    if (-not (Test-Path -LiteralPath $exe)) { Write-Host "  joystick daemon not built (build_khtpm_strip_win.ps1): no game pad"; return }
    $p = Get-CimInstance Win32_Process -Filter "Name='khtpm_joystick_daemon.exe'" -ErrorAction SilentlyContinue | Where-Object { $_.ExecutablePath -eq $exe } | Select-Object -First 1
    $id = if ($p) { $p.ProcessId } else { (Start-Process -FilePath $exe -ArgumentList "`"$($HOUSE -replace '\\','/')`"","joy0" -WindowStyle Hidden -PassThru).Id }
    [System.IO.File]::WriteAllText((Join-Path $script:DATA "pieces\system\window_owned.txt"), "$id`n")
    Write-Host "  joystick daemon pid=$id"
}

function Get-BvSessionRow {
    # ledger_peers row for this instance, or $null. PRISC_PROJECT_ROOT must be
    # the DATA root (the projector's host_root), same as find_board_session.
    $peers = Join-Path $BV_DIR "ops\+x\ledger_peers.exe"
    if (-not (Test-Path -LiteralPath $peers)) { return $null }
    $env:PRISC_PROJECT_ROOT = $DATA
    $out = & $peers widget 2>$null
    foreach ($line in $out) {
        if ($line -match ("\|board-viewer:" + [regex]::Escape((Split-Path -Leaf $DATA)) + "\|(\d+)\s*`$")) {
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
                     @((Join-Path $HOUSE "&.widgits\_shared-lib\ops\+x\page_start_op.exe"), $runner, (Join-Path $HOUSE "&.widgits\_shared-lib\ops\build_page_start_op.sh")),
                     @((Join-Path $HOUSE "&.widgits\_shared-lib\ops\+x\book_path_op.exe"), $runner, (Join-Path $HOUSE "&.widgits\_shared-lib\ops\build_book_path_op.sh")),
                     @((Join-Path $HOUSE "&.widgits\_shared-lib\ops\+x\cpu_gate.exe"), $runner, (Join-Path $HOUSE "&.widgits\_shared-lib\ops\build_cpu_gate.sh")),
                     @((Join-Path $PKG "ops\+x\pchq_board_projector.exe"), $runner, (Join-Path $PKG "ops\build_pchq_board_projector.sh")),
                     @((Join-Path $BV_DIR "ops\+x\bv_render_3d.exe"), (Join-Path $BV_DIR "scripts\build.ps1"), ""),
                     @((Join-Path $PKG "ops\+x\pc_menu_input.exe"), (Join-Path $PKG "scripts\build.ps1"), ""))) {
        if (Test-Path -LiteralPath $s[0]) { continue }
        if ($s[2]) { $o = & powershell -NoProfile -ExecutionPolicy Bypass -File $s[1] $s[2] 2>&1 } else { $o = & powershell -NoProfile -ExecutionPolicy Bypass -File $s[1] 2>&1 }
        Write-Host "  built: $($o | Select-Object -Last 1)"
    }
    Invoke-BuildPageHooks
}

function Invoke-BuildPageHooks {
    # The page-change tools board\page_hooks.pdl names (house people, HUD lines, page camera, doom stamps...). A missing one is skipped without a word
    # when a page opens, so build each from its own source (ops\name.c beside its +x) with the harness's gcc front.
    $front = Join-Path $HOUSE "&.widgits\_shared-lib\harness\ops\+x\win-path"
    $hooks = Join-Path $APP "board\page_hooks.pdl"
    if (-not (Test-Path -LiteralPath (Join-Path $front "gcc.exe")) -or -not (Test-Path -LiteralPath $hooks)) { return }
    $old = $env:Path; $env:Path = "$front;C:\msys64\mingw64\bin;$old"
    try {
        $names = @(Get-Content -LiteralPath $hooks -Encoding UTF8 | Where-Object { $_ -like 'HOOK*' } | ForEach-Object { ($_.Split('|')[2]).Trim() })
        # Walking in the Doom-rules books (doom, huum) goes through doom_event.sh, which stops (exit 9) when its tools are not built yet.
        $walk = Join-Path $HOUSE "@.apps\piececraft-hq\ops\doom_event.sh"
        if (Test-Path -LiteralPath $walk) { $names += [regex]::Matches((Get-Content -LiteralPath $walk -Raw), '@\.apps/[a-z0-9_-]+/ops/\+x/[a-z0-9_]+\.\+x') | ForEach-Object { $_.Value } }
        $names += '@.apps/huum/ops/+x/huum_people_op.+x', '@.apps/huum/ops/+x/huum_chat_op.+x'      # that script names these two only through a loop
        foreach ($name in ($names | Select-Object -Unique)) {
            $out = Join-Path $HOUSE ($name -replace '/', '\')
            if (Test-Path -LiteralPath $out) { continue }
            $src = Join-Path (Split-Path (Split-Path $out)) ((Split-Path $out -Leaf) -replace '\.\+x$', '.c')
            if (-not (Test-Path -LiteralPath $src)) { Write-Warning "  page tool has no source: $src"; continue }
            $libs = @('-lm'); if (Select-String -LiteralPath $src -Pattern '#include <png.h>' -SimpleMatch -Quiet) { $libs += '-lpng', '-lz' }
            New-Item -ItemType Directory -Force -Path (Split-Path $out) | Out-Null
            & (Join-Path $front "gcc.exe") -std=gnu11 -O2 -w -o $out $src @libs 2>&1 | Select-Object -First 2 | Out-Host
            if (Test-Path -LiteralPath $out) { Copy-Item -LiteralPath $out -Destination ($out -replace '\.\+x$', '.exe') -Force; Write-Host "  built: $(Split-Path $out -Leaf)" }
        }
    } finally { $env:Path = $old }
}

function Invoke-Run {
    Write-Host "=== rpg-edit-hq Windows launcher ===" -ForegroundColor Cyan
    $gate = Join-Path $HOUSE "&.widgits\_shared-lib\ops\+x\cpu_gate.exe"      # as open_board.sh: do not start on a machine that is already busy (waits up to 90 s)
    if (Test-Path -LiteralPath $gate) { & $gate ($HOUSE -replace "\\","/") check --wait 90 | Out-Null; if ($LASTEXITCODE -ne 0) { Write-Warning "the machine is too busy right now (cpu_gate): not opening"; return 1 } }
    if (-not (Test-Path -LiteralPath $RENDER_BIN)) { Write-Error "MISSING $RENDER_BIN (build the strip first)"; return 1 }
    if (-not (Test-Path -LiteralPath $BOARD_TPL)) { Write-Error "MISSING $BOARD_TPL"; return 1 }
    Invoke-BuildMissing
    $script:BD = Join-Path $APP "board"
    $extra = [bool](Get-EditorWindows)
    if ($extra) { New-ExtraBoard; Write-Host "  an editor window is already open: this one gets its own data, $DATA" }
    Invoke-InstanceInit
    Set-BoardState
    $open = Get-OpenBook; $book = $open[0]; $page = $open[1]      # read before the engine starts: it may write its own page
    Invoke-Export3d
    [void](Invoke-EnsureEngine)

    # board-viewer engine session (once): ledger-checked, detached like
    # open_pchq_board.sh's start_engine (a job-hosted session dies with it).
    if (-not (Get-BvSessionRow)) {
        Write-Host "  starting board-viewer widget for $(Split-Path -Leaf $DATA)..."
        $bvBtn = Join-Path $BV_DIR "button.ps1"
        Start-Process powershell -ArgumentList '-NoProfile','-ExecutionPolicy','Bypass','-File',$bvBtn,'run-widget',$DATA `
            -WorkingDirectory $BV_DIR -WindowStyle Hidden | Out-Null
        $ok = $false
        for ($i = 0; $i -lt 90; $i++) {
            Start-Sleep -Seconds 2
            if (Get-BvSessionRow) { $ok = $true; break }
        }
        if (-not $ok) { Write-Warning "  widget session did not register in ~3 min - opening window anyway (projector will show loading until it does)" }
    } else {
        Write-Host "  board-viewer session already live"
    }

    Invoke-EnsureDaemon

    # no editor window is open here unless this is an extra one: then nothing is replaced. Otherwise clear a leftover projector.
    if (-not $extra) {
        Get-Process -Name pchq_board_projector -ErrorAction SilentlyContinue | ForEach-Object { Stop-Process -Id $_.Id -Force -ErrorAction SilentlyContinue }
        Start-Sleep -Seconds 1
    }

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
    Invoke-EnsureJoystick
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
    # once the page has loaded: the cursor goes to the page start cell (or its middle), then the sidebars used last come back (open_board.sh tail)
    Start-Sleep -Seconds 8
    $ps = Join-Path $HOUSE "&.widgits\_shared-lib\ops\+x\page_start_op.exe"; $bs = Read-Key (Join-Path $BD "state\ui.txt") "bv_session"
    if ($bs -and (Test-Path -LiteralPath $ps)) { Write-Host "  $(& $ps ($DATA -replace "\\","/") $book $page $bs)" }
    foreach ($t in @(@("edit_prefs.exe", "show"), @("pal_side.exe", "restore"))) { $x = Join-Path $APP "ops\+x\$($t[0])"; if (Test-Path -LiteralPath $x) { & $x ($HOUSE -replace "\\","/") $t[1] | Out-Null } }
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
    Get-CimInstance Win32_Process -Filter "Name='khtpm_joystick_daemon.exe'" -ErrorAction SilentlyContinue | Where-Object { $_.ExecutablePath -like "$OPS_DIR*" } | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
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
