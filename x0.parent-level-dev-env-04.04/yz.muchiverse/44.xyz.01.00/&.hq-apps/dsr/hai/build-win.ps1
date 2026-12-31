# Windows only. Builds the hai chat (the separate harnecient-hai repo, branch hai) and sets up its data folder with this game's pack and action.
# The hai source is not changed and not copied into the house. Linux keeps using &.hq-apps/hai-cli/button.sh.
param([string]$Hai = "$env:USERPROFILE\tools\hai")
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not (Test-Path "$Hai\src\ops\hai.c")) { git clone --quiet --depth 1 --branch hai https://github.com/jbro885wgu/harnecient-hai.git "$Hai\src" }
$env:Path = "C:\msys64\mingw64\bin;$env:Path"
gcc -std=gnu11 -O2 -w -include "$here\win_strcasestr.h" -I "$Hai\src\ops" -o "$Hai\hai.exe" "$Hai\src\ops\hai.c" "$Hai\src\ops\hai_chat_core.c"
if ($LASTEXITCODE -ne 0) { throw 'compile failed' }
gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o "$Hai\hai_bots.exe" "$here\hai_bots.c"
if ($LASTEXITCODE -ne 0) { throw 'hai_bots compile failed' }
if (-not (Test-Path "$Hai\data")) { Copy-Item -Recurse "$Hai\src\chat\data" "$Hai\data" }
Copy-Item "$here\packs\markets.pdl" "$Hai\data\packs\" -Force
Copy-Item "$here\actions\dsr.pdl" "$Hai\data\actions\" -Force
if (-not (Test-Path "$Hai\chat.ledger")) { "/pack markets", "/act play = dsr.play" | & "$Hai\hai.exe" "$Hai\data" "$Hai\chat.ledger" | Out-Null }
"built $Hai\hai.exe"
