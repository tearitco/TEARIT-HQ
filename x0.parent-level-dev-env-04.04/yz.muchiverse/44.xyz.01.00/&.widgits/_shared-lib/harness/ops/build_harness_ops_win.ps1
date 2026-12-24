# build_harness_ops_win.ps1 - the Windows mirror of build_harness_ops.sh for the harness itself (2026-12-24).
# Builds into +x\: harness_case_op.exe, harness_verdict_op.exe, and win-path\ with the gcc front (win_gcc_op.c), house_posix.a and a copy of the taskbar's win-compat headers.
# The game and data ops are built by the cases themselves, through that front.
$ErrorActionPreference = 'Stop'
$ops = $PSScriptRoot
$tb = Join-Path $ops '..\..\..\..\_.monads\_.livedesk-taskbar\ops'
$x = Join-Path $ops '+x'; $wp = Join-Path $x 'win-path'; $obj = Join-Path $wp 'obj'
New-Item -ItemType Directory -Force -Path $obj, (Join-Path $ops '..\results') | Out-Null
function Invoke-Tool([string]$exe, [string[]]$a) { & $exe @a; if ($LASTEXITCODE -ne 0) { throw "$exe failed ($LASTEXITCODE): $($a -join ' ')" } }
$cf = @('-std=gnu11', '-O2', '-Wall', '-Wextra', '-Wno-format-truncation')
Invoke-Tool 'windres' @("$ops\harness_utf8.rc", '-O', 'coff', '-o', "$obj\utf8.o")
Invoke-Tool 'gcc' ($cf + @('-Wno-unused-function', '-o', "$x\harness_case_op.exe", "$ops\harness_case_op.c", "$obj\utf8.o"))
Invoke-Tool 'gcc' ($cf + @('-Wno-unused-function', '-o', "$x\harness_verdict_op.exe", "$ops\harness_verdict_op.c", "$obj\utf8.o"))
Invoke-Tool 'gcc' ($cf + @('-o', "$wp\gcc.exe", "$ops\win_gcc_op.c", "$obj\utf8.o"))
Copy-Item -LiteralPath (Join-Path $tb 'win-compat') -Destination $wp -Recurse -Force
Copy-Item -LiteralPath (Join-Path $tb "khtpm_strip_x11_win.h") -Destination $wp -Force      # the X11 headers include it from two folders up
Set-Content -LiteralPath "$wp\khtpm_strip_posix_win.h" -Encoding ascii -Value "/* empty: house_posix_more.h already gives these calls */"
$ci = @('-std=gnu11', '-O2', '-w', '-I', $tb, '-I', (Join-Path $tb 'win-compat'), '-include', (Join-Path $tb 'win-compat\khtpm_win_compat_prelude.h'))
Invoke-Tool 'gcc' ($ci + @('-c', (Join-Path $tb 'khtpm_win_compat.c'), '-o', "$obj\compat.o"))
Invoke-Tool "gcc" ($cf + @("-Wno-cast-function-type", "-I", $tb, "-c", (Join-Path $tb "house_posix_more_win.c"), "-o", "$obj\more.o"))
Invoke-Tool 'gcc' ($cf + @('-c', "$ops\harness_posix_init_win.c", '-o', "$obj\init.o"))
if (Test-Path -LiteralPath "$wp\house_posix.a") { Remove-Item -LiteralPath "$wp\house_posix.a" }
Invoke-Tool 'ar' @('rcs', "$wp\house_posix.a", "$obj\compat.o", "$obj\more.o", "$obj\init.o", "$obj\utf8.o")
Invoke-Tool "gcc" ($ci + @("-c", (Join-Path $tb "khtpm_strip_x11_win.c"), "-o", "$obj\x11.o"))
if (Test-Path -LiteralPath "$wp\house_x11.a") { Remove-Item -LiteralPath "$wp\house_x11.a" }
Invoke-Tool "ar" @("rcs", "$wp\house_x11.a", "$obj\x11.o")
Invoke-Tool "$wp\gcc.exe" ($cf + @('-o', "$wp\pgrep.exe", "$ops\win_pgrep_op.c"))
Write-Host 'OK harness_case_op.exe, harness_verdict_op.exe, win-path\gcc.exe, win-path\house_posix.a, win-path\pgrep.exe'
