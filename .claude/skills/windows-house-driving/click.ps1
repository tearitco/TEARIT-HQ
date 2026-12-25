# click.ps1 - see SKILL.md beside this file
param([int]$Id, [int]$X, [int]$Y)
Add-Type 'using System; using System.Runtime.InteropServices; public class M { [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l); }'
$h = (Get-Process -Id $Id).MainWindowHandle; $l = [IntPtr]($X + ($Y -shl 16))
[void][M]::PostMessage($h, 0x200, [IntPtr]0, $l); [void][M]::PostMessage($h, 0x201, [IntPtr]1, $l); Start-Sleep -Milliseconds 80; [void][M]::PostMessage($h, 0x202, [IntPtr]0, $l)
