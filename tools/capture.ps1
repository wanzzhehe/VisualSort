#requires -Version 7.0
<#
.SYNOPSIS
Captures a screenshot of the running VisualSort main window.

.DESCRIPTION
Uses PrintWindow (default) or a screen copy (-Screen) to save a PNG of the
first VisualSort process window. Intended for manual / regression screenshots.

.PARAMETER Out
Output PNG path, relative to the current directory (default: build\shots\shot.png).

.PARAMETER Screen
Copy pixels from the screen instead of using PrintWindow.
#>
[CmdletBinding()]
param(
    [string]$Out = 'build\shots\shot.png',
    [switch]$Screen
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

Add-Type -AssemblyName System.Drawing.Common
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;

public static class CaptureWin
{
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT
    {
        public int Left;
        public int Top;
        public int Right;
        public int Bottom;
    }

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool SetProcessDPIAware();

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdc, uint flags);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool SetForegroundWindow(IntPtr hWnd);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool SetWindowPos(IntPtr hWnd, IntPtr insertAfter, int x, int y, int cx, int cy, uint flags);
}
'@

$null = [CaptureWin]::SetProcessDPIAware()
$process = Get-Process -Name VisualSort -ErrorAction Stop | Select-Object -First 1
$hwnd = $process.MainWindowHandle
$rect = [CaptureWin+RECT]::new()
$null = [CaptureWin]::GetWindowRect($hwnd, [ref]$rect)
$width = $rect.Right - $rect.Left
$height = $rect.Bottom - $rect.Top
Write-Host "window: $($rect.Left),$($rect.Top) ${width}x${height}"

$fullOut = [System.IO.Path]::GetFullPath($Out, $PWD.ProviderPath)
$outDir = [System.IO.Path]::GetDirectoryName($fullOut)
if ($outDir) { $null = [System.IO.Directory]::CreateDirectory($outDir) }

$bitmap = [System.Drawing.Bitmap]::new($width, $height)
$graphics = [System.Drawing.Graphics]::FromImage($bitmap)
try {
    if ($Screen) {
        $null = [CaptureWin]::SetWindowPos($hwnd, [IntPtr]::new(-1), $rect.Left, $rect.Top, $width, $height, 0x0050)
        $null = [CaptureWin]::SetForegroundWindow($hwnd)
        Start-Sleep -Milliseconds 500
        $graphics.CopyFromScreen($rect.Left, $rect.Top, 0, 0, $bitmap.Size)
    } else {
        $hdc = $graphics.GetHdc()
        try {
            $ok = [CaptureWin]::PrintWindow($hwnd, $hdc, 2)
        } finally {
            $graphics.ReleaseHdc($hdc)
        }
        Write-Host "PrintWindow: $ok"
    }
    $bitmap.Save($fullOut, [System.Drawing.Imaging.ImageFormat]::Png)
} finally {
    $graphics.Dispose()
    $bitmap.Dispose()
}
Write-Host "saved $Out"
