# build.ps1 - Windows build for board-viewer (parity with build.sh)
$ErrorActionPreference = "Continue"
$SCRIPT_DIR = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
Set-Location -LiteralPath $SCRIPT_DIR

$MSYS = "C:\msys64\mingw64\bin"
if (Test-Path $MSYS) {
    if ($env:Path -notlike "*$MSYS*") { $env:Path = "$MSYS;$env:Path" }
}

$HOUSE = Split-Path (Split-Path $SCRIPT_DIR -Parent) -Parent
New-Item -ItemType Directory -Path "ops\+x","system" -Force | Out-Null
# The programs come from build.sh itself, so this list cannot fall behind it (it had: bv_render_3d and bv_menu_input no longer compiled here).
& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $HOUSE "&.widgits\_shared-lib\ops\build_sh_win.ps1") (Join-Path $SCRIPT_DIR "scripts\build.sh")
$rc = $LASTEXITCODE

Write-Host "--- system bins from 014.wsr ---"
$wsr = Get-ChildItem -LiteralPath $HOUSE -Directory -EA SilentlyContinue |
    Where-Object { $_.Name -like "014.wsr*" } | Select-Object -First 1
if ($wsr) {
    foreach ($b in @("prisc+x","keyboard_input","renderer","chtpm_parser_pal","chtpm_rgb_render","gl_mirror")) {
        $copied = $false
        foreach ($ext in @(".exe","")) {
            $src = Join-Path $wsr.FullName "system\$b$ext"
            if (Test-Path -LiteralPath $src) {
                Copy-Item -LiteralPath $src -Destination "system\$b.exe" -Force
                Write-Host "  OK $b.exe"
                $copied = $true
                break
            }
        }
        if (-not $copied) { Write-Host "  MISS $b" }
    }
} else {
    Write-Host "WARN: no 014.wsr for system copy"
}

# prisc+x: compiled from the shared source, not copied: the prebuilt one runs `exec` through cmd.exe, which cannot start ./ops/+x/bv_dispatch.+x, so the 3D view was drawn once and never again.
$front = Join-Path $HOUSE "&.widgits\_shared-lib\harness\ops\+x\win-path\gcc.exe"
& $front -std=gnu11 -O2 -w -o "system\prisc+x.exe" (Join-Path $HOUSE "&.widgits\_shared-lib\system\prisc+x.c")
if ($LASTEXITCODE -ne 0) { $rc = 1; Write-Host "  FAIL prisc+x.exe" } else { Write-Host "  OK prisc+x.exe (built from _shared-lib)" }

foreach ($glut in @("C:\msys64\mingw64\bin\libfreeglut.dll","C:\msys64\mingw64\bin\freeglut.dll")) {
    if (Test-Path $glut) {
        Copy-Item $glut "system\$(Split-Path $glut -Leaf)" -Force
        Write-Host "  OK $(Split-Path $glut -Leaf)"
        break
    }
}

Write-Host "build ok (rc=$rc)"
exit $rc
