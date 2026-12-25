# shot.ps1 - see SKILL.md beside this file
param([int]$Id, [string]$Out)
Add-Type -ReferencedAssemblies System.Drawing @'
using System; using System.Drawing; using System.Drawing.Imaging; using System.Runtime.InteropServices;
public class Sh { [DllImport("user32.dll")] public static extern bool SetProcessDPIAware(); [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr d, uint f); public struct R { public int l,t,r,b; } [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out R r);
public static string Go(IntPtr h, string f) { R r; GetWindowRect(h, out r); int w=r.r-r.l, k=r.b-r.t; using (var b = new Bitmap(w,k)) { using (var g = Graphics.FromImage(b)) { IntPtr d = g.GetHdc(); PrintWindow(h,d,2); g.ReleaseHdc(d); } b.Save(f, ImageFormat.Png); } return w+"x"+k+" at "+r.l+","+r.t; } }
'@
[void][Sh]::SetProcessDPIAware(); $p = Get-Process -Id $Id; $p.Refresh(); [Sh]::Go($p.MainWindowHandle, $Out)
