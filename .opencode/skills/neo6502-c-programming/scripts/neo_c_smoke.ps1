# Scripted emulator check for a packaged Neo6502 C program (.neo) on Windows.
#
# Starts the SDL emulator, waits for its window, captures the client area with
# PrintWindow, decodes the console text grid with the NeoBasic skill's decoder,
# asserts expected strings, and optionally injects a key afterwards.
#
# The program must be a packaged .neo file. Run it as `neo app.neo`, not
# `neo app.neo@800 cold`.
#
# Examples:
#   .\neo_c_smoke.ps1 ..\..\templates\starter\main.neo -Expect "Neo6502 C starter"
#   .\neo_c_smoke.ps1 main.neo -Expect "Press a key" -Key space
#
# Requirements: Windows PowerShell, Python 3 with Pillow, and the emulator.

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true, Position = 0)]
    [string]$Program,

    [string[]]$Expect = @(),
    [string[]]$Key = @(),

    [string]$Emulator = $env:NEO_SMOKE_EMULATOR,
    [string]$Decoder,
    [string]$Font,
    [string]$Storage,
    [string]$WorkDir = $(Join-Path $env:TEMP 'neo-c-smoke'),

    [string]$Fg = '204,204,204',
    [string]$Bg = '0,0,68',
    [int]$X0 = 27,
    [int]$Y0 = 60,
    [int]$Cw = 18,
    [int]$Ch = 24,
    [int]$WindowTimeout = 15,
    [int]$BootDelay = 4,
    [double]$InputDelay = 0.5,
    [double]$FinalDelay = 0.5
)

$ErrorActionPreference = 'Stop'

$skill = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not $Decoder) {
    $Decoder = Join-Path $skill '..\neobasic-programming\scripts\decode_neo_console.py'
}
if (-not $Font) {
    $Font = Join-Path $skill '..\neobasic-programming\assets\font_5x7.h'
}

function Fail([string]$message) {
    Write-Error $message
    exit 1
}

if (-not $Emulator) {
    $candidates = @(
        (Join-Path $skill '..\..\..\..\neo6502\neo.exe'),
        (Join-Path $env:USERPROFILE 'Documents\neo6502\neo.exe'),
        (Join-Path $env:USERPROFILE 'neo6502\neo.exe'),
        'C:\neo6502\neo.exe'
    )
    foreach ($c in $candidates) {
        if (Test-Path $c) { $Emulator = (Resolve-Path $c).Path; break }
    }
}
if (-not $Emulator) { Fail 'emulator not found; set NEO_SMOKE_EMULATOR or pass -Emulator' }
if (-not (Test-Path $Emulator)) { Fail "emulator not found: $Emulator" }
if (-not (Test-Path $Decoder)) { Fail "decoder not found: $Decoder" }
if (-not (Test-Path $Font)) { Fail "font header not found: $Font" }
if (-not (Test-Path $Program)) { Fail "program not found: $Program" }
if (-not (Get-Command python -ErrorAction SilentlyContinue)) { Fail 'python is required' }
python -c 'import PIL' 2>$null
if ($LASTEXITCODE -ne 0) { Fail 'Pillow is required by decode_neo_console.py' }

$Program = (Resolve-Path $Program).Path
$programDir = Split-Path -Parent $Program
$programName = Split-Path -Leaf $Program
if ($Storage) {
    if (-not (Test-Path $Storage)) { Fail "storage directory not found: $Storage" }
    $Storage = (Resolve-Path $Storage).Path
}

New-Item -ItemType Directory -Force -Path $WorkDir | Out-Null
$WorkDir = (Resolve-Path $WorkDir).Path
$log = Join-Path $WorkDir 'emulator.log'
$beforeShot = Join-Path $WorkDir 'screen-before.png'
$afterShot = Join-Path $WorkDir 'screen-after.png'
$decodedFile = Join-Path $WorkDir 'decoded.txt'
Remove-Item -Force -ErrorAction SilentlyContinue $log, $beforeShot, $afterShot, $decodedFile

Add-Type -AssemblyName System.Drawing
if (-not ('NeoCWin32' -as [type])) {
    Add-Type @"
using System;
using System.Runtime.InteropServices;
public class NeoCWin32 {
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT { public int Left; public int Top; public int Right; public int Bottom; }
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint mapType);
}
"@
}

function Save-Window([string]$path) {
    $r = New-Object NeoCWin32+RECT
    if (-not [NeoCWin32]::GetClientRect($script:winHandle, [ref]$r)) { Fail 'GetClientRect failed' }
    $w = $r.Right - $r.Left
    $h = $r.Bottom - $r.Top
    if ($w -le 0 -or $h -le 0) { Fail 'emulator window has no client area' }
    $bmp = New-Object System.Drawing.Bitmap($w, $h)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $hdc = $g.GetHdc()
    try {
        if (-not [NeoCWin32]::PrintWindow($script:winHandle, $hdc, 1)) { Fail 'PrintWindow failed' }
    } finally {
        $g.ReleaseHdc($hdc)
        $g.Dispose()
    }
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    Write-Host "Captured $path"
}

function Send-Key([string]$name) {
    $map = @{
        'space' = 0x20; 'return' = 0x0D; 'enter' = 0x0D; 'escape' = 0x1B; 'esc' = 0x1B
        'left' = 0x25; 'up' = 0x26; 'right' = 0x27; 'down' = 0x28
        'a' = 0x41; 'b' = 0x42; 'c' = 0x43; 'd' = 0x44; 'e' = 0x45; 'f' = 0x46
        'g' = 0x47; 'h' = 0x48; 'i' = 0x49; 'j' = 0x4A; 'k' = 0x4B; 'l' = 0x4C
        'm' = 0x4D; 'n' = 0x4E; 'o' = 0x4F; 'p' = 0x50; 'q' = 0x51; 'r' = 0x52
        's' = 0x53; 't' = 0x54; 'u' = 0x55; 'v' = 0x56; 'w' = 0x57; 'x' = 0x58
        'y' = 0x59; 'z' = 0x5A
    }
    $vk = if ($map.ContainsKey($name.ToLowerInvariant())) {
        [uint32]$map[$name.ToLowerInvariant()]
    } elseif ($name -match '^0x[0-9a-fA-F]+$') {
        [Convert]::ToUInt32($name, 16)
    } elseif ($name -match '^\d+$') {
        [uint32]$name
    } else {
        Fail "unknown key name: $name (use space/return/escape/arrow/a-z or a VK number)"
    }
    $scan = [NeoCWin32]::MapVirtualKey($vk, 0)
    $down = [IntPtr]([int64](1 -bor ($scan -shl 16)))
    $up = [IntPtr]([int64](1 -bor ($scan -shl 16) -bor 0xC0000000))
    [NeoCWin32]::PostMessage($script:winHandle, 0x100, [IntPtr]$vk, $down) | Out-Null
    Start-Sleep -Milliseconds 60
    [NeoCWin32]::PostMessage($script:winHandle, 0x101, [IntPtr]$vk, $up) | Out-Null
    Start-Sleep -Milliseconds ([int]($InputDelay * 1000))
}

$emuArgs = @()
if ($Storage) { $emuArgs += "path:$Storage" }
$emuArgs += $programName

$process = $null
try {
    $process = Start-Process -FilePath $Emulator -ArgumentList $emuArgs -WorkingDirectory $programDir -PassThru
    $deadline = (Get-Date).AddSeconds($WindowTimeout)
    while ($true) {
        Start-Sleep -Milliseconds 250
        $process.Refresh()
        if ($process.HasExited) { Fail "emulator exited early (code $($process.ExitCode))" }
        if ($process.MainWindowHandle -ne 0) { break }
        if ((Get-Date) -gt $deadline) { Fail "emulator window did not appear within $WindowTimeout s" }
    }
    $script:winHandle = $process.MainWindowHandle
    Start-Sleep -Seconds $BootDelay

    Save-Window $beforeShot

    foreach ($k in $Key) { Send-Key $k }
    if ($Key.Count -gt 0) {
        Start-Sleep -Seconds $FinalDelay
        Save-Window $afterShot
    }

    $decodeArgs = @(
        $Decoder,
        '--x0', $X0, '--y0', $Y0, '--cw', $Cw, '--ch', $Ch,
        '--fg-rgb', $Fg, '--bg-rgb', $Bg,
        $beforeShot, $Font
    )
    & python @decodeArgs | Out-File -FilePath $decodedFile -Encoding utf8
    if ($LASTEXITCODE -ne 0) { Fail 'console decode failed' }

    if ($Key.Count -gt 0) {
        $afterDecoded = Join-Path $WorkDir 'decoded-after.txt'
        $decodeAfterArgs = @(
            $Decoder,
            '--x0', $X0, '--y0', $Y0, '--cw', $Cw, '--ch', $Ch,
            '--fg-rgb', $Fg, '--bg-rgb', $Bg,
            $afterShot, $Font
        )
        & python @decodeAfterArgs | Out-File -FilePath $afterDecoded -Encoding utf8
    }

    $text = Get-Content -Raw -Path $decodedFile
    $failures = 0
    foreach ($expected in $Expect) {
        if ($text -notlike "*$expected*") {
            Write-Host "FAIL: expected text not found: $expected" -ForegroundColor Red
            $failures++
        }
    }
    if ($failures -gt 0) {
        Write-Host '--- decoded console ---'
        Get-Content $decodedFile
        Fail "$failures expectation(s) failed"
    }

    Write-Host 'PASS: scripted Neo6502 C emulator check'
    Write-Host "  screenshot: $beforeShot"
    Write-Host "  decoded:    $decodedFile"
    if ($Key.Count -gt 0) { Write-Host "  after keys: $afterShot" }
}
finally {
    if ($process -and -not $process.HasExited) {
        Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
    }
}
