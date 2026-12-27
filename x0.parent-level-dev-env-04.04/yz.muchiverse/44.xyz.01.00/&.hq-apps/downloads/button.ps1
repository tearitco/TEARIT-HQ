# button.ps1 - Windows launcher for the Downloads list. Builds the op once, reads the list, opens the window.
# Linux has no launcher for this toy yet.
param([Parameter(Position = 0)][string]$Action = "run")
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$house = Split-Path (Split-Path $here -Parent) -Parent
$op = Join-Path $here "ops\+x\dl_op.+x"
if (-not (Test-Path -LiteralPath $op)) { & (Join-Path $here "ops\build.ps1") }
if ($Action -eq "run") {
    $si = New-Object System.Diagnostics.ProcessStartInfo
    $si.FileName = $op; $si.Arguments = "list `"$here`""; $si.UseShellExecute = $false; $si.CreateNoWindow = $true
    ([System.Diagnostics.Process]::Start($si)).WaitForExit(25000) | Out-Null
}
& (Join-Path $house "_.monads\_.livedesk-taskbar\ops\win_toy_button.ps1") $here $Action
exit $LASTEXITCODE
