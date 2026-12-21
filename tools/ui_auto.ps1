param([Parameter(Mandatory=$true)][string]$Actions)
# Tiny UI automation helper for manual/regression screenshots of VisualSort.
# Sends window messages directly (no real mouse needed) so it works on any desktop.
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class UiAuto {
 [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
 [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
 [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
 [DllImport("user32.dll")] public static extern bool RedrawWindow(IntPtr h, IntPtr r, IntPtr reg, uint flags);
 [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool BringWindowToTop(IntPtr h);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
 [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
 [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
 [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
 [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
 [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint a, uint b, bool attach);
 [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
 [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
 public struct RECT { public int Left, Top, Right, Bottom; }
 public struct POINT { public int X, Y; }
}
'@
[UiAuto]::SetProcessDPIAware() | Out-Null
$proc = Get-Process VisualSort -ErrorAction Stop | Select-Object -First 1
$hwnd = $proc.MainWindowHandle
$dpi = [UiAuto]::GetDpiForWindow($hwnd)
$scale = $dpi / 96.0
[UiAuto]::ShowWindow($hwnd, 5) | Out-Null
$script:cr = New-Object UiAuto+RECT
$script:wr = New-Object UiAuto+RECT
$script:origin = New-Object UiAuto+POINT
function Get-ClientOrigin {
  [UiAuto]::ClientToScreen($hwnd, [ref]$script:origin) | Out-Null
}
Get-ClientOrigin
[UiAuto]::GetClientRect($hwnd, [ref]$script:cr) | Out-Null
[UiAuto]::GetWindowRect($hwnd, [ref]$script:wr) | Out-Null
Write-Host "hwnd=$hwnd dpi=$dpi scale=$scale client=$($script:cr.Right)x$($script:cr.Bottom) window=$($script:wr.Right-$script:wr.Left)x$($script:wr.Bottom-$script:wr.Top) origin=$($script:origin.X),$($script:origin.Y)"

function MakeLParam([int]$x, [int]$y) { return [IntPtr](($y -band 0xFFFF) -shl 16 -bor ($x -band 0xFFFF)) }
function Move-To([double]$lx, [double]$ly) {
  $px = [int][Math]::Round($lx * $scale); $py = [int][Math]::Round($ly * $scale)
  [UiAuto]::PostMessage($hwnd, 0x0200, [IntPtr]0, (MakeLParam $px $py)) | Out-Null
}
function Click-At([double]$lx, [double]$ly) {
  Move-To $lx $ly
  Start-Sleep -Milliseconds 40
  $px = [int][Math]::Round($lx * $scale); $py = [int][Math]::Round($ly * $scale)
  [UiAuto]::SetCursorPos($script:origin.X + $px, $script:origin.Y + $py) | Out-Null
  [UiAuto]::PostMessage($hwnd, 0x0201, [IntPtr]1, (MakeLParam $px $py)) | Out-Null
  Start-Sleep -Milliseconds 40
  [UiAuto]::PostMessage($hwnd, 0x0202, [IntPtr]0, (MakeLParam $px $py)) | Out-Null
  Start-Sleep -Milliseconds 50
}
function Double-Click-At([double]$lx, [double]$ly) {
  Click-At $lx $ly
  Start-Sleep -Milliseconds 60
  $px = [int][Math]::Round($lx * $scale); $py = [int][Math]::Round($ly * $scale)
  [UiAuto]::PostMessage($hwnd, 0x0203, [IntPtr]1, (MakeLParam $px $py)) | Out-Null
  Start-Sleep -Milliseconds 40
  [UiAuto]::PostMessage($hwnd, 0x0202, [IntPtr]0, (MakeLParam $px $py)) | Out-Null
  Start-Sleep -Milliseconds 80
}
function Mouse-Down([double]$lx, [double]$ly) {
  Move-To $lx $ly
  Start-Sleep -Milliseconds 30
  $px = [int][Math]::Round($lx * $scale); $py = [int][Math]::Round($ly * $scale)
  [UiAuto]::SetCursorPos($script:origin.X + $px, $script:origin.Y + $py) | Out-Null
  [UiAuto]::PostMessage($hwnd, 0x0201, [IntPtr]1, (MakeLParam $px $py)) | Out-Null
}
function Mouse-Up([double]$lx, [double]$ly) {
  Move-To $lx $ly
  Start-Sleep -Milliseconds 30
  $px = [int][Math]::Round($lx * $scale); $py = [int][Math]::Round($ly * $scale)
  [UiAuto]::SetCursorPos($script:origin.X + $px, $script:origin.Y + $py) | Out-Null
  [UiAuto]::PostMessage($hwnd, 0x0202, [IntPtr]0, (MakeLParam $px $py)) | Out-Null
  Start-Sleep -Milliseconds 40
}
function Key-Code([string]$name) {
  switch ($name) {
    'space' { return 0x20 } 'enter' { return 0x0D } 'esc' { return 0x1B } 'back' { return 0x08 }
    'del' { return 0x2E } 'tab' { return 0x09 } 'left' { return 0x25 } 'up' { return 0x26 }
    'right' { return 0x27 } 'down' { return 0x28 } 'home' { return 0x24 } 'end' { return 0x23 }
    default {
      if ($name.Length -eq 1 -and -not [char]::IsDigit($name[0])) { $u = ([string]$name).ToUpper(); return [int][char]$u[0] }
      if ($name.StartsWith('0x') -or $name.StartsWith('0X')) { return [Convert]::ToInt32($name.Substring(2), 16) }
      return [int]$name
    }
  }
}
function Send-Key([string]$name, [switch]$KeyUp) {
  $vk = Key-Code $name
  if ($KeyUp) { [UiAuto]::PostMessage($hwnd, 0x0101, [IntPtr]$vk, [IntPtr]0) | Out-Null }
  else { [UiAuto]::PostMessage($hwnd, 0x0100, [IntPtr]$vk, [IntPtr]0) | Out-Null }
  Start-Sleep -Milliseconds 25
}
function Send-Char([int]$code) {
  [UiAuto]::PostMessage($hwnd, 0x0102, [IntPtr]$code, [IntPtr]1) | Out-Null
  Start-Sleep -Milliseconds 12
}
function Ensure-Foreground {
  $fg = [UiAuto]::GetForegroundWindow()
  $fgPid = 0
  $fgThread = [UiAuto]::GetWindowThreadProcessId($fg, [ref]$fgPid)
  $me = [UiAuto]::GetCurrentThreadId()
  [UiAuto]::AttachThreadInput($me, $fgThread, $true) | Out-Null
  [UiAuto]::ShowWindow($hwnd, 5) | Out-Null
  [UiAuto]::SetWindowPos($hwnd, [IntPtr](-1), 0, 0, 0, 0, 0x0013) | Out-Null
  [UiAuto]::BringWindowToTop($hwnd) | Out-Null
  [UiAuto]::SetForegroundWindow($hwnd) | Out-Null
  [UiAuto]::AttachThreadInput($me, $fgThread, $false) | Out-Null
  Start-Sleep -Milliseconds 80
}
function Send-CtrlKey([string]$name) {
  Ensure-Foreground
  $vk = [byte](Key-Code $name)
  [UiAuto]::keybd_event(0x11, 0, 0, [UIntPtr]::Zero)
  Start-Sleep -Milliseconds 30
  [UiAuto]::keybd_event($vk, 0, 0, [UIntPtr]::Zero)
  Start-Sleep -Milliseconds 30
  [UiAuto]::keybd_event($vk, 0, 2, [UIntPtr]::Zero)
  [UiAuto]::keybd_event(0x11, 0, 2, [UIntPtr]::Zero)
  Start-Sleep -Milliseconds 80
}
function Capture([string]$path) {
  [UiAuto]::RedrawWindow($hwnd, [IntPtr]::Zero, [IntPtr]::Zero, 0x0585) | Out-Null
  Start-Sleep -Milliseconds 120
  [UiAuto]::GetWindowRect($hwnd, [ref]$script:wr) | Out-Null
  $w = $script:wr.Right - $script:wr.Left; $h = $script:wr.Bottom - $script:wr.Top
  $bmp = New-Object System.Drawing.Bitmap $w, $h
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $hdc = $g.GetHdc()
  [UiAuto]::PrintWindow($hwnd, $hdc, 2) | Out-Null
  $g.ReleaseHdc($hdc)
  $dir = Split-Path $path
  if ($dir) { New-Item -ItemType Directory -Force -Path $dir | Out-Null }
  $bmp.Save((Join-Path (Get-Location) $path))
  $g.Dispose(); $bmp.Dispose()
  Write-Host "shot $path (${w}x${h})"
}

foreach ($action in ($Actions -split ';')) {
  $a = $action.Trim()
  if (-not $a) { continue }
  $idx = $a.IndexOf(':')
  $cmd = if ($idx -ge 0) { $a.Substring(0, $idx) } else { $a }
  $arg = if ($idx -ge 0) { $a.Substring($idx + 1) } else { '' }
  switch ($cmd) {
    'click' { $p = $arg -split ','; Click-At ([double]$p[0]) ([double]$p[1]) }
    'dblclick' { $p = $arg -split ','; Double-Click-At ([double]$p[0]) ([double]$p[1]) }
    'down'  { $p = $arg -split ','; Mouse-Down ([double]$p[0]) ([double]$p[1]) }
    'up'    { $p = $arg -split ','; Mouse-Up ([double]$p[0]) ([double]$p[1]) }
    'move'  { $p = $arg -split ','; Move-To ([double]$p[0]) ([double]$p[1]); Start-Sleep -Milliseconds 60 }
    'key'   { Send-Key $arg }
    'keyup' { Send-Key $arg -KeyUp }
    'type'  { foreach ($ch in $arg.ToCharArray()) { Send-Char ([int]$ch) } }
    'ctrl'  { Send-CtrlKey $arg }
    'paste' {
      Set-Clipboard -Value $arg
      Send-CtrlKey 'v'
    }
    'paste64' {
      $text = [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String($arg))
      Set-Clipboard -Value $text
      Send-CtrlKey 'v'
    }
    'cut'   { Send-CtrlKey 'x' }
    'copy'  { Send-CtrlKey 'c' }
    'selectall' { Send-CtrlKey 'a' }
    'fg'    {
      Ensure-Foreground
      Write-Host "foreground=$([UiAuto]::GetForegroundWindow()) ours=$hwnd"
    }
    'sleep' { Start-Sleep -Milliseconds ([int]$arg) }
    'shot'  { Capture $arg }
    'wheel' {
      $p = $arg -split ','
      $lx = [double]$p[0]; $ly = [double]$p[1]; $delta = [int]$p[2]
      $px = [int][Math]::Round($lx * $scale); $py = [int][Math]::Round($ly * $scale)
      $sx = $script:origin.X + $px; $sy = $script:origin.Y + $py
      $wp = [IntPtr]((($delta -band 0xFFFF) -shl 16) -bor ($sx -band 0xFFFF))
      $lp = [IntPtr]((($sy -band 0xFFFF) -shl 16) -bor ($sx -band 0xFFFF))
      [UiAuto]::PostMessage($hwnd, 0x020A, $wp, $lp) | Out-Null
      Start-Sleep -Milliseconds 80
    }
    'reposition' {
      $p = $arg -split ','
      [UiAuto]::SetWindowPos($hwnd, [IntPtr](-1), [int]$p[0], [int]$p[1], [int]$p[2], [int]$p[3], 0x0014) | Out-Null
      Start-Sleep -Milliseconds 150
      Get-ClientOrigin
      [UiAuto]::GetClientRect($hwnd, [ref]$script:cr) | Out-Null
      Write-Host "repositioned client=$($script:cr.Right)x$($script:cr.Bottom) origin=$($script:origin.X),$($script:origin.Y)"
    }
    'dims' {
      Get-ClientOrigin
      [UiAuto]::GetClientRect($hwnd, [ref]$script:cr) | Out-Null
      Write-Host "client=$($script:cr.Right)x$($script:cr.Bottom) origin=$($script:origin.X),$($script:origin.Y)"
    }
    default { Write-Host "unknown action: $a" }
  }
}
