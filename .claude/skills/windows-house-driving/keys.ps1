# keys.ps1 - see SKILL.md beside this file
param([int]$Id, [string]$Text)
Add-Type 'using System; using System.Runtime.InteropServices; public class K { [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l); [DllImport("user32.dll")] public static extern short VkKeyScan(char c); [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint c, uint t); }'
$h = (Get-Process -Id $Id).MainWindowHandle
foreach ($c in $Text.ToCharArray()) { $vk = [K]::VkKeyScan($c) -band 0xff; $l = 1 -bor ([K]::MapVirtualKey($vk, 0) -shl 16); [void][K]::PostMessage($h, 0x100, [IntPtr]$vk, [IntPtr]$l); [void][K]::PostMessage($h, 0x101, [IntPtr]$vk, [IntPtr]($l -bor 0xC0000000L)); Start-Sleep -Milliseconds 60 }
