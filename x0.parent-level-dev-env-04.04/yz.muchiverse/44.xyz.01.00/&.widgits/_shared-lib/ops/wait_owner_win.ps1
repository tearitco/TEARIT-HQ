# wait_owner_win.ps1 - dot-source, then: Wait-ProcessOrOwner <process> <project dir>
# Returns when the process ends, or when the board window that owns this project has been gone for two checks in a row (15 to 30 s, long enough for a window that is being replaced).
# Windows twin of the owner rules open_board.sh / open_pchq_board.sh give the process registry: the engine and the board-viewer end with their window. The window's launcher
# writes its pid to <project>\pieces\system\board_window.pid, the file Linux uses. A file older than this launcher is from an earlier run and is ignored; no file = no owner, wait for the process only.
function Wait-ProcessOrOwner($Process, [string]$Project) {
    $file = Join-Path $Project "pieces\system\board_window.pid"; $since = (Get-Process -Id $PID).StartTime; $gone = 0
    while (-not $Process.WaitForExit(15000)) {
        $f = Get-Item -LiteralPath $file -ErrorAction SilentlyContinue
        if (-not $f -or $f.LastWriteTime -lt $since) { continue }
        $owner = 0; [void][int]::TryParse([string](Get-Content -LiteralPath $file -TotalCount 1 -ErrorAction SilentlyContinue), [ref]$owner)
        if ($owner -le 0) { continue }
        if (Get-Process -Id $owner -ErrorAction SilentlyContinue | Where-Object { $_.ProcessName -like 'khtpm_core_render*' }) { $gone = 0; continue }
        if (++$gone -ge 2) { Write-Host "the board window (pid $owner) is gone: ending with it"; return }
    }
}
