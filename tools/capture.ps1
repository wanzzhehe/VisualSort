param([string]$Out = "build\shots\shot.png", [switch]$Screen)
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class CaptureWin {
 [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
 [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
 [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
 [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
 public struct RECT { public int Left, Top, Right, Bottom; }
}
'@
[CaptureWin]::SetProcessDPIAware() | Out-Null
$p = Get-Process VisualSort -ErrorAction Stop | Select-Object -First 1
$h = $p.MainWindowHandle
$r = New-Object CaptureWin+RECT
[CaptureWin]::GetWindowRect($h, [ref]$r) | Out-Null
$w = $r.Right - $r.Left; $hh = $r.Bottom - $r.Top
Write-Host "window: $($r.Left),$($r.Top) ${w}x${hh}"
New-Item -ItemType Directory -Force -Path (Split-Path $Out) | Out-Null
$bmp = New-Object System.Drawing.Bitmap $w, $hh
$g = [System.Drawing.Graphics]::FromImage($bmp)
if ($Screen) {
  [CaptureWin]::SetWindowPos($h, [IntPtr](-1), $r.Left, $r.Top, $w, $hh, 0x0050) | Out-Null
  [CaptureWin]::SetForegroundWindow($h) | Out-Null
  Start-Sleep -Milliseconds 500
  $g.CopyFromScreen($r.Left, $r.Top, 0, 0, $bmp.Size)
} else {
  $hdc = $g.GetHdc()
  $ok = [CaptureWin]::PrintWindow($h, $hdc, 2)
  $g.ReleaseHdc($hdc)
  Write-Host "PrintWindow: $ok"
}
$bmp.Save((Join-Path (Get-Location) $Out))
$g.Dispose(); $bmp.Dispose()
Write-Host "saved $Out"
