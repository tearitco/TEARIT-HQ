# build_sh_win.ps1 - run a Linux build script of the house on Windows (2026-12-24).
# Usage: build_sh_win.ps1 <script.sh> [arguments]
# The script itself is not changed and no list of programs is kept here, so Windows builds what Linux builds. It runs in Git's sh, with the
# harness's gcc front (win_gcc_op.c) first on the path; the front supplies the Linux calls.
# Windows launchers look for name.exe, so every program it builds in ops\+x or system gets that name too.
param([Parameter(Mandatory = $true, Position = 0)][string]$Script, [Parameter(ValueFromRemainingArguments = $true)][string[]]$Rest)
$ErrorActionPreference = 'Continue'
$Script = (Resolve-Path -LiteralPath $Script -ErrorAction Stop).ProviderPath
$h = Join-Path $PSScriptRoot '..\harness\ops'
$front = Join-Path $h '+x\win-path'
if (-not (Test-Path -LiteralPath (Join-Path $front 'gcc.exe'))) { & (Join-Path $h 'build_harness_ops_win.ps1') }
$front = (Resolve-Path -LiteralPath $front).ProviderPath
$sh = $null
$git = Get-Command git -ErrorAction SilentlyContinue
if ($git) { $sh = Join-Path (Split-Path (Split-Path $git.Source)) 'usr\bin\sh.exe' }
if (-not $sh -or -not (Test-Path -LiteralPath $sh)) { $sh = Join-Path $env:ProgramFiles 'Git\usr\bin\sh.exe' }
if (-not (Test-Path -LiteralPath $sh)) { Write-Host 'build_sh_win: Git for Windows is needed (its sh.exe)'; exit 1 }
$old = $env:Path
$env:Path = "$front;$(Split-Path $sh);C:\msys64\mingw64\bin;$old"
$t0 = Get-Date
try { & $sh ($Script -replace '\\', '/') @Rest; $rc = $LASTEXITCODE } finally { $env:Path = $old }
$dir = Split-Path $Script
$n = 0
foreach ($d in @($dir, (Join-Path $dir 'ops'), (Join-Path (Split-Path $dir) 'ops'))) {
    $x = Join-Path $d '+x'
    if (-not (Test-Path -LiteralPath $x)) { continue }
    foreach ($f in Get-ChildItem -LiteralPath $x -File | Where-Object { $_.Name -like "*.+x" -and $_.LastWriteTime -ge $t0 }) {
        Copy-Item -LiteralPath $f.FullName -Destination ($f.FullName -replace "\.\+x$", ".exe") -Force; $n++
    }
}
$sys = Join-Path (Split-Path $dir) "system"
if (Test-Path -LiteralPath $sys) {
    foreach ($f in Get-ChildItem -LiteralPath $sys -File | Where-Object { -not $_.Extension -and $_.LastWriteTime -ge $t0 }) {
        $b = New-Object byte[] 2; $s = [IO.File]::OpenRead($f.FullName); [void]$s.Read($b, 0, 2); $s.Close()
        if ($b[0] -eq 0x4D -and $b[1] -eq 0x5A) { Copy-Item -LiteralPath $f.FullName -Destination "$($f.FullName).exe" -Force; $n++ }      # a Linux program copied from another folder keeps its name
    }
}
Write-Host "build_sh_win: $(Split-Path $Script -Leaf) ended with $rc, $n programs"
exit $rc
