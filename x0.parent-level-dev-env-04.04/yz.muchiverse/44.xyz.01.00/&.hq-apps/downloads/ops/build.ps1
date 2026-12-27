# Windows build of the downloads list op. ASCII only.
$ops = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location -LiteralPath $ops
if (Test-Path "C:\msys64\mingw64\bin") { $env:Path = "C:\msys64\mingw64\bin;$env:Path" }
New-Item -ItemType Directory -Force -Path "+x" | Out-Null
& gcc -std=c11 -O2 -w dl_op.c -o "+x/dl_op.+x"
