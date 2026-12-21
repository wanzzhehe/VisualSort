#requires -Version 7.0
<#
.SYNOPSIS
Tiny UI automation helper for manual / regression screenshots of VisualSort.

.DESCRIPTION
Sends window messages directly to the running VisualSort process (no real mouse
needed) so it works on any desktop. Coordinates are logical client pixels
(multiplied by the window DPI scale internally). Actions are separated by ';',
for example: "click:1217,389; sleep:250; shot:build\shots\shot.png".

Supported actions:
  click:x,y            move cursor, left click
  dblclick:x,y         click followed by WM_LBUTTONDBLCLK
  down:x,y / up:x,y    press / release the left mouse button
  move:x,y             mouse move
  key:name / keyup:name  post WM_KEYDOWN / WM_KEYUP (named keys or VK number/0x..)
  type:text            post WM_CHAR for each character
  ctrl:name            send Ctrl+<key> via keybd_event
  paste:text / paste64:base64  put text on the clipboard and send Ctrl+V
  cut / copy / selectall
  fg                   bring the window to the foreground
  sleep:ms             wait
  shot:path            save a PNG of the window
  wheel:x,y,delta      post WM_MOUSEWHEEL at a logical client position
  reposition:x,y,w,h   move / resize the window
  dims                 print client size and screen origin

.PARAMETER Actions
Semicolon-separated action list.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [ValidateNotNullOrEmpty()]
    [string]$Actions
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

Add-Type -AssemblyName System.Drawing.Common
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;

public static class UiAuto
{
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT
    {
        public int Left;
        public int Top;
        public int Right;
        public int Bottom;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct POINT
    {
        public int X;
        public int Y;
    }

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool SetProcessDPIAware();

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool PostMessage(IntPtr hWnd, uint msg, IntPtr wParam, IntPtr lParam);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool GetClientRect(IntPtr hWnd, out RECT rect);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool ClientToScreen(IntPtr hWnd, ref POINT point);

    [DllImport("user32.dll")]
    public static extern uint GetDpiForWindow(IntPtr hWnd);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdc, uint flags);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool RedrawWindow(IntPtr hWnd, IntPtr rect, IntPtr region, uint flags);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool SetForegroundWindow(IntPtr hWnd);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool BringWindowToTop(IntPtr hWnd);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool SetWindowPos(IntPtr hWnd, IntPtr insertAfter, int x, int y, int cx, int cy, uint flags);

    [DllImport("user32.dll")]
    public static extern IntPtr GetForegroundWindow();

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool ShowWindow(IntPtr hWnd, int cmd);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool SetCursorPos(int x, int y);

    [DllImport("user32.dll")]
    public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint processId);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool AttachThreadInput(uint attach, uint attachTo, bool enable);

    [DllImport("kernel32.dll")]
    public static extern uint GetCurrentThreadId();

    [DllImport("user32.dll")]
    public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extraInfo);
}
'@

$null = [UiAuto]::SetProcessDPIAware()
$process = Get-Process -Name VisualSort -ErrorAction Stop | Select-Object -First 1
$hwnd = $process.MainWindowHandle
$dpi = [UiAuto]::GetDpiForWindow($hwnd)
$script:Scale = $dpi / 96.0
$null = [UiAuto]::ShowWindow($hwnd, 5)
$script:ClientRect = [UiAuto+RECT]::new()
$script:WindowRect = [UiAuto+RECT]::new()
$script:Origin = [UiAuto+POINT]::new()

$script:SpecialKeys = @{
    space = 0x20
    enter = 0x0D
    esc   = 0x1B
    back  = 0x08
    del   = 0x2E
    tab   = 0x09
    left  = 0x25
    up    = 0x26
    right = 0x27
    down  = 0x28
    home  = 0x24
    end   = 0x23
}

function Update-ClientOrigin {
    # ClientToScreen treats the passed POINT as client coordinates, so reset it
    # before each query instead of feeding the previous screen position back in.
    $script:Origin = [UiAuto+POINT]::new()
    $null = [UiAuto]::ClientToScreen($hwnd, [ref]$script:Origin)
}

function Get-ClientPoint {
    param(
        [Parameter(Mandatory)][double]$Lx,
        [Parameter(Mandatory)][double]$Ly
    )
    [System.Drawing.Point]::new(
        [int][Math]::Round($Lx * $script:Scale),
        [int][Math]::Round($Ly * $script:Scale))
}

function ConvertTo-PointPair {
    param([Parameter(Mandatory)][string]$Text)
    $parts = $Text -split ','
    [double[]]@([double]$parts[0], [double]$parts[1])
}

function New-WindowLParam {
    param([Parameter(Mandatory)][System.Drawing.Point]$Point)
    [IntPtr]::new((([long]$Point.Y -band 0xFFFF) -shl 16) -bor ([long]$Point.X -band 0xFFFF))
}

function Send-WindowMessage {
    param(
        [Parameter(Mandatory)][uint32]$Message,
        [long]$WParam = 0,
        [Parameter(Mandatory)][System.Drawing.Point]$Point
    )
    $null = [UiAuto]::PostMessage($hwnd, $Message, [IntPtr]::new($WParam), (New-WindowLParam $Point))
}

function Move-Cursor {
    param([Parameter(Mandatory)][System.Drawing.Point]$Point)
    $null = [UiAuto]::SetCursorPos($script:Origin.X + $Point.X, $script:Origin.Y + $Point.Y)
}

function Move-To {
    param([double]$Lx, [double]$Ly)
    Send-WindowMessage -Message 0x0200 -Point (Get-ClientPoint $Lx $Ly)
}

function Click-At {
    param([double]$Lx, [double]$Ly)
    Move-To $Lx $Ly
    Start-Sleep -Milliseconds 40
    $point = Get-ClientPoint $Lx $Ly
    Move-Cursor $point
    Send-WindowMessage -Message 0x0201 -WParam 1 -Point $point
    Start-Sleep -Milliseconds 40
    Send-WindowMessage -Message 0x0202 -Point $point
    Start-Sleep -Milliseconds 50
}

function Double-Click-At {
    param([double]$Lx, [double]$Ly)
    Click-At $Lx $Ly
    Start-Sleep -Milliseconds 60
    $point = Get-ClientPoint $Lx $Ly
    Send-WindowMessage -Message 0x0203 -WParam 1 -Point $point
    Start-Sleep -Milliseconds 40
    Send-WindowMessage -Message 0x0202 -Point $point
    Start-Sleep -Milliseconds 80
}

function Mouse-Down {
    param([double]$Lx, [double]$Ly)
    Move-To $Lx $Ly
    Start-Sleep -Milliseconds 30
    $point = Get-ClientPoint $Lx $Ly
    Move-Cursor $point
    Send-WindowMessage -Message 0x0201 -WParam 1 -Point $point
}

function Mouse-Up {
    param([double]$Lx, [double]$Ly)
    Move-To $Lx $Ly
    Start-Sleep -Milliseconds 30
    $point = Get-ClientPoint $Lx $Ly
    Move-Cursor $point
    Send-WindowMessage -Message 0x0202 -Point $point
    Start-Sleep -Milliseconds 40
}

function Get-KeyCode {
    param([Parameter(Mandatory)][string]$Name)
    $lower = $Name.ToLowerInvariant()
    if ($script:SpecialKeys.ContainsKey($lower)) { return [int]$script:SpecialKeys[$lower] }
    if ($Name.Length -eq 1 -and -not [char]::IsDigit($Name[0])) {
        return [int]$Name.ToUpperInvariant()[0]
    }
    if ($Name -match '^0[xX](?<hex>[0-9A-Fa-f]+)$') {
        return [Convert]::ToInt32($Matches['hex'], 16)
    }
    return [int]$Name
}

function Send-Key {
    param([Parameter(Mandatory)][string]$Name, [switch]$KeyUp)
    $vk = Get-KeyCode $Name
    $message = $KeyUp ? 0x0101 : 0x0100
    $null = [UiAuto]::PostMessage($hwnd, $message, [IntPtr]::new($vk), [IntPtr]::Zero)
    Start-Sleep -Milliseconds 25
}

function Send-Char {
    param([Parameter(Mandatory)][int]$Code)
    $null = [UiAuto]::PostMessage($hwnd, 0x0102, [IntPtr]::new($Code), [IntPtr]::new(1))
    Start-Sleep -Milliseconds 12
}

function Ensure-Foreground {
    $foreground = [UiAuto]::GetForegroundWindow()
    [uint32]$foregroundPid = 0
    $foregroundThread = [UiAuto]::GetWindowThreadProcessId($foreground, [ref]$foregroundPid)
    $currentThread = [UiAuto]::GetCurrentThreadId()
    $null = [UiAuto]::AttachThreadInput($currentThread, $foregroundThread, $true)
    try {
        $null = [UiAuto]::ShowWindow($hwnd, 5)
        $null = [UiAuto]::SetWindowPos($hwnd, [IntPtr]::new(-1), 0, 0, 0, 0, 0x0013)
        $null = [UiAuto]::BringWindowToTop($hwnd)
        $null = [UiAuto]::SetForegroundWindow($hwnd)
    } finally {
        $null = [UiAuto]::AttachThreadInput($currentThread, $foregroundThread, $false)
    }
    Start-Sleep -Milliseconds 80
}

function Send-CtrlKey {
    param([Parameter(Mandatory)][string]$Name)
    Ensure-Foreground
    $vk = [byte](Get-KeyCode $Name)
    [UiAuto]::keybd_event(0x11, 0, 0, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 30
    [UiAuto]::keybd_event($vk, 0, 0, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 30
    [UiAuto]::keybd_event($vk, 0, 2, [UIntPtr]::Zero)
    [UiAuto]::keybd_event(0x11, 0, 2, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 80
}

function Save-WindowShot {
    param([Parameter(Mandatory)][string]$Path)
    $null = [UiAuto]::RedrawWindow($hwnd, [IntPtr]::Zero, [IntPtr]::Zero, 0x0585)
    Start-Sleep -Milliseconds 120
    $null = [UiAuto]::GetWindowRect($hwnd, [ref]$script:WindowRect)
    $width = $script:WindowRect.Right - $script:WindowRect.Left
    $height = $script:WindowRect.Bottom - $script:WindowRect.Top
    $bitmap = [System.Drawing.Bitmap]::new($width, $height)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    try {
        $hdc = $graphics.GetHdc()
        try {
            $null = [UiAuto]::PrintWindow($hwnd, $hdc, 2)
        } finally {
            $graphics.ReleaseHdc($hdc)
        }
        $fullPath = [System.IO.Path]::GetFullPath($Path, $PWD.ProviderPath)
        $dir = [System.IO.Path]::GetDirectoryName($fullPath)
        if ($dir) { $null = [System.IO.Directory]::CreateDirectory($dir) }
        $bitmap.Save($fullPath, [System.Drawing.Imaging.ImageFormat]::Png)
    } finally {
        $graphics.Dispose()
        $bitmap.Dispose()
    }
    Write-Host "shot $Path (${width}x${height})"
}

Update-ClientOrigin
$null = [UiAuto]::GetClientRect($hwnd, [ref]$script:ClientRect)
$null = [UiAuto]::GetWindowRect($hwnd, [ref]$script:WindowRect)
Write-Host "hwnd=$hwnd dpi=$dpi scale=$($script:Scale) client=$($script:ClientRect.Right)x$($script:ClientRect.Bottom) window=$($script:WindowRect.Right-$script:WindowRect.Left)x$($script:WindowRect.Bottom-$script:WindowRect.Top) origin=$($script:Origin.X),$($script:Origin.Y)"

foreach ($rawAction in ($Actions -split ';')) {
    $action = $rawAction.Trim()
    if (-not $action) { continue }
    $cmd, $arg = $action -split ':', 2
    $arg = $arg ?? ''
    switch ($cmd) {
        'click' {
            $p = ConvertTo-PointPair $arg
            Click-At $p[0] $p[1]
        }
        'dblclick' {
            $p = ConvertTo-PointPair $arg
            Double-Click-At $p[0] $p[1]
        }
        'down' {
            $p = ConvertTo-PointPair $arg
            Mouse-Down $p[0] $p[1]
        }
        'up' {
            $p = ConvertTo-PointPair $arg
            Mouse-Up $p[0] $p[1]
        }
        'move' {
            $p = ConvertTo-PointPair $arg
            Move-To $p[0] $p[1]
            Start-Sleep -Milliseconds 60
        }
        'key' { Send-Key $arg }
        'keyup' { Send-Key $arg -KeyUp }
        'type' {
            foreach ($ch in $arg.ToCharArray()) { Send-Char ([int]$ch) }
        }
        'ctrl' { Send-CtrlKey $arg }
        'paste' {
            Set-Clipboard -Value $arg
            Send-CtrlKey 'v'
        }
        'paste64' {
            $text = [System.Text.Encoding]::UTF8.GetString([Convert]::FromBase64String($arg))
            Set-Clipboard -Value $text
            Send-CtrlKey 'v'
        }
        'cut' { Send-CtrlKey 'x' }
        'copy' { Send-CtrlKey 'c' }
        'selectall' { Send-CtrlKey 'a' }
        'fg' {
            Ensure-Foreground
            Write-Host "foreground=$([UiAuto]::GetForegroundWindow()) ours=$hwnd"
        }
        'sleep' { Start-Sleep -Milliseconds ([int]$arg) }
        'shot' { Save-WindowShot $arg }
        'wheel' {
            $p = $arg -split ','
            $point = Get-ClientPoint ([double]$p[0]) ([double]$p[1])
            $delta = [int]$p[2]
            $sx = $script:Origin.X + $point.X
            $sy = $script:Origin.Y + $point.Y
            $wParam = [IntPtr]::new((([long]$delta -band 0xFFFF) -shl 16) -bor ([long]$sx -band 0xFFFF))
            $lParam = [IntPtr]::new((([long]$sy -band 0xFFFF) -shl 16) -bor ([long]$sx -band 0xFFFF))
            $null = [UiAuto]::PostMessage($hwnd, 0x020A, $wParam, $lParam)
            Start-Sleep -Milliseconds 80
        }
        'reposition' {
            $p = $arg -split ','
            $null = [UiAuto]::SetWindowPos($hwnd, [IntPtr]::new(-1), [int]$p[0], [int]$p[1], [int]$p[2], [int]$p[3], 0x0014)
            Start-Sleep -Milliseconds 150
            Update-ClientOrigin
            $null = [UiAuto]::GetClientRect($hwnd, [ref]$script:ClientRect)
            Write-Host "repositioned client=$($script:ClientRect.Right)x$($script:ClientRect.Bottom) origin=$($script:Origin.X),$($script:Origin.Y)"
        }
        'dims' {
            Update-ClientOrigin
            $null = [UiAuto]::GetClientRect($hwnd, [ref]$script:ClientRect)
            Write-Host "client=$($script:ClientRect.Right)x$($script:ClientRect.Bottom) origin=$($script:Origin.X),$($script:Origin.Y)"
        }
        default { Write-Host "unknown action: $action" }
    }
}
