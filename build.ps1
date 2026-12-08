#!/usr/bin/env pwsh
# Build the Missile Command C port from Windows PowerShell.
#
# Layout: sources in src/, headers in include/, this script, the .sh twin
# and the neo6502.cfg linker config in the project root.
#
# If cl65.exe is on PATH it is used directly.  Otherwise the script calls
# build.sh inside WSL (cc65 built in WSL is the common setup on this machine).
#
# Usage:
#   .\build.ps1
#   $env:NEO_C_ROOT = 'C:\path\to\Neo6502-programs'; .\build.ps1
#   $env:NEO_EXECZIP = 'C:\path\to\exec.zip'; .\build.ps1
#   .\build.ps1 -NoPackage
#   .\build.ps1 -Dist       # also assemble dist\msl-cmd(.zip)
#
# -Dist packages dist\msl-cmd\ with mc.neo, graphics.gfx and a short
# README.txt, then zips it to dist\msl-cmd.zip.

param(
    [switch]$NoPackage,
    [switch]$Dist
)

$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$skill = Join-Path $root '.opencode/skills/neo6502-c-programming'
$homeDir = if ($env:USERPROFILE) { $env:USERPROFILE } elseif ($env:HOME) { $env:HOME } else { $HOME }

$sources = @(
    'src/main.c', 'src/game.c', 'src/entities.c', 'src/collide.c', 'src/input.c',
    'src/render.c', 'src/scenery.c', 'src/ui.c', 'src/sounds.c', 'src/neo6502_api.c'
)

function Find-NeoRoot {
    if ($env:NEO_C_ROOT) { return $env:NEO_C_ROOT }
    $candidates = @((Join-Path $skill 'vendor/Neo6502-programs'), '/tmp/neocskill/Neo6502-programs')
    if ($homeDir) {
        $candidates += (Join-Path $homeDir '.local/share/neo6502-c/Neo6502-programs')
    }
    foreach ($c in $candidates) {
        if (Test-Path (Join-Path $c 'Neo6502_nonelib')) { return $c }
    }
    return $null
}

function Invoke-BashBuild {
    param([switch]$NoPackage, [switch]$Dist)

    $buildScript = Join-Path $root 'build.sh'
    if (-not (Test-Path $buildScript)) {
        throw "build.sh not found at $buildScript"
    }

    $args = @()
    if ($NoPackage) { $args += '--no-package' }
    if ($Dist) { $args += '--dist' }

    & bash $buildScript @args
    exit $LASTEXITCODE
}

if ($NoPackage) { $env:NEO_NO_PACKAGE = '1' }

$cl65 = Get-Command cl65 -ErrorAction SilentlyContinue
if (-not $cl65) {
    if (-not $IsWindows) {
        Write-Host 'cl65 not on PATH; delegating to native bash build.sh'
        Invoke-BashBuild -NoPackage:$NoPackage -Dist:$Dist
    }

    Write-Host 'cl65.exe not on PATH; delegating to WSL build.sh'
    $wslRoot = (wsl wslpath -a ($root -replace '\\', '/')).Trim()
    $envPrefix = ''
    if ($env:NEO_C_ROOT) {
        $wslNeo = (wsl wslpath -a ($env:NEO_C_ROOT -replace '\\', '/')).Trim()
        $envPrefix += "NEO_C_ROOT='$wslNeo' "
    }
    if ($env:NEO_EXECZIP) {
        $wslExec = (wsl wslpath -a ($env:NEO_EXECZIP -replace '\\', '/')).Trim()
        $envPrefix += "NEO_EXECZIP='$wslExec' "
    }
    if ($env:MC_EXTRA_FLAGS) {
        $envPrefix += "MC_EXTRA_FLAGS='$($env:MC_EXTRA_FLAGS)' "
    }
    $wslCmd = "cd '$wslRoot' && ${envPrefix}./build.sh"
    if ($NoPackage) { $wslCmd += ' --no-package' }
    if ($Dist) { $wslCmd += ' --dist' }
    wsl bash -lc $wslCmd
    exit $LASTEXITCODE
}

$neoRoot = Find-NeoRoot
if (-not $neoRoot) {
    throw "PeteGollan's Neo6502-programs checkout not found. Set NEO_C_ROOT or run scripts/setup-upstream.ps1."
}

$cl65Path = (Resolve-Path $cl65.Source).Path
$cl65Item = Get-Item -LiteralPath $cl65Path -ErrorAction SilentlyContinue
if ($cl65Item -and $cl65Item.LinkType -and $cl65Item.Target) {
    $cl65Path = if ($cl65Item.Target -is [array]) { $cl65Item.Target[0] } else { $cl65Item.Target }
}
$cl65Dir = Split-Path -Parent (Split-Path -Parent $cl65Path)
$cc65Include = Join-Path $cl65Dir 'share/cc65/include'
$cc65Asminc = Join-Path $cl65Dir 'share/cc65/asminc'
if ((Test-Path $cc65Include) -and (Test-Path $cc65Asminc)) {
    $env:CC65_INC = $cc65Include
    $env:CA65_INC = $cc65Asminc
}

Write-Host "Using upstream: $neoRoot"
$extraArgs = @()
if ($env:MC_EXTRA_FLAGS) { $extraArgs = @($env:MC_EXTRA_FLAGS -split '\s+') }
& $cl65.Source `
    --lib-path (Join-Path $neoRoot 'Neo6502_nonelib') `
    --lib-path (Join-Path $neoRoot 'Neo6502_libs') `
    -I (Join-Path $neoRoot 'Neo6502inc') `
    -I (Join-Path $root 'include') `
    --static-locals -t none -C (Join-Path $root 'neo6502.cfg') -O --cpu 65c02 `
    $extraArgs `
    -m (Join-Path $root 'mc.map') `
    -o (Join-Path $root 'mc.nee') `
    ($sources | ForEach-Object { Join-Path $root $_ }) `
    (Join-Path $neoRoot 'Neo6502_libs/api.lib')
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Built $(Join-Path $root 'mc.nee')"
if ($NoPackage) { exit 0 }

$execzip = $env:NEO_EXECZIP
if (-not $execzip) {
    $execCandidates = @((Join-Path (Split-Path -Parent $root) 'neo6502/exec.zip'))
    if ($homeDir) {
        $execCandidates += (Join-Path $homeDir 'Documents/neo6502/exec.zip')
        $execCandidates += (Join-Path $homeDir 'neo6502/exec.zip')
    }
    foreach ($c in $execCandidates) {
        if (Test-Path $c) { $execzip = (Resolve-Path $c).Path; break }
    }
}
if (-not $execzip -or -not (Test-Path $execzip)) {
    Write-Warning "exec.zip not found; mc.nee is built but not packaged. Set NEO_EXECZIP."
    exit 0
}

Push-Location $root
try {
    & python $execzip 'mc.nee@800' 'run@800' '-omc.neo'
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
finally { Pop-Location }

Write-Host "Packaged $root\mc.neo"

if (-not $Dist) { exit 0 }

# Distribution: dist\msl-cmd\ with the executable and the sprite bank,
# zipped to dist\msl-cmd.zip (same layout as build.sh's --dist).
$distDir = Join-Path $root 'dist/msl-cmd'
$gfx = Join-Path $root 'storage/graphics.gfx'
if (-not (Test-Path (Join-Path $root 'mc.neo'))) { throw 'mc.neo missing; cannot assemble -Dist output' }
if (-not (Test-Path $gfx)) { throw "sprite bank missing: $gfx" }
Remove-Item -Force -Recurse (Join-Path $root 'dist') -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path $distDir | Out-Null
Copy-Item (Join-Path $root 'mc.neo') $distDir
Copy-Item $gfx $distDir
$blit = Join-Path $root 'storage/BLIT.ENABLE'
if (Test-Path $blit) { Copy-Item $blit $distDir }
@'
Missile Command (Neo6502, C) - distribution
===========================================

mc.neo        the game
graphics.gfx  the sprite bank (17 sprites) the game loads at start
BLIT.ENABLE   optional marker (blitter cache is on by default)

Keep these files together in this subdirectory: the game looks for
graphics.gfx in its storage root, and keeping them here means this
graphics.gfx cannot overwrite (or be overwritten by) another game's
graphics.gfx already installed on the drive.

Real hardware: copy this whole folder to the root of the Neo6502's
drive and load the game from NeoBASIC, e.g.

    LOAD "MSL-CMD/MC.NEO"

The game locates graphics.gfx inside its own folder by itself (reported
working on real hardware from the msl-cmd subdirectory), and a game
over saves HIGS into the folder too, so nothing leaks to the drive root.

Emulator: point the storage path at this folder and run the game:

    neo path:<this-folder> <this-folder>/mc.neo

Controls: mouse to aim, click or Z to fire ABMs, ESC to quit
(Ctrl+ESC leaves the emulator).
'@ | Set-Content -Path (Join-Path $distDir 'README.txt') -Encoding Ascii
Compress-Archive -Path $distDir -DestinationPath (Join-Path $root 'dist/msl-cmd.zip') -Force
Write-Host "Packaged $(Join-Path $root 'dist/msl-cmd.zip')"
