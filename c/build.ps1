# Build the Missile Command C port from Windows PowerShell.
#
# If cl65.exe is on PATH it is used directly.  Otherwise the script calls
# build.sh inside WSL (cc65 built in WSL is the common setup on this machine).
#
# Usage:
#   .\build.ps1
#   $env:NEO_C_ROOT = 'C:\path\to\Neo6502-programs'; .\build.ps1
#   $env:NEO_EXECZIP = 'C:\path\to\exec.zip'; .\build.ps1
#   .\build.ps1 -NoPackage

param(
    [switch]$NoPackage
)

$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$root = Split-Path -Parent $here
$skill = Join-Path $root '.opencode\skills\neo6502-c-programming'

$sources = @(
    'main.c', 'game.c', 'entities.c', 'collide.c', 'input.c',
    'render.c', 'scenery.c', 'ui.c', 'sounds.c', 'neo6502_api.c'
)

function Find-NeoRoot {
    if ($env:NEO_C_ROOT) { return $env:NEO_C_ROOT }
    $candidates = @(
        (Join-Path $skill 'vendor\Neo6502-programs'),
        (Join-Path $env:USERPROFILE '.local\share\neo6502-c\Neo6502-programs')
    )
    foreach ($c in $candidates) {
        if (Test-Path (Join-Path $c 'Neo6502_nonelib')) { return $c }
    }
    return $null
}

if ($NoPackage) { $env:NEO_NO_PACKAGE = '1' }

$cl65 = Get-Command cl65 -ErrorAction SilentlyContinue
if (-not $cl65) {
    Write-Host 'cl65.exe not on PATH; delegating to WSL build.sh'
    $wslHere = (wsl wslpath -a ($here -replace '\\', '/')).Trim()
    $envPrefix = ''
    if ($env:NEO_C_ROOT) {
        $wslRoot = (wsl wslpath -a ($env:NEO_C_ROOT -replace '\\', '/')).Trim()
        $envPrefix += "NEO_C_ROOT='$wslRoot' "
    }
    if ($env:NEO_EXECZIP) {
        $wslExec = (wsl wslpath -a ($env:NEO_EXECZIP -replace '\\', '/')).Trim()
        $envPrefix += "NEO_EXECZIP='$wslExec' "
    }
    if ($env:MC_EXTRA_FLAGS) {
        $envPrefix += "MC_EXTRA_FLAGS='$($env:MC_EXTRA_FLAGS)' "
    }
    $wslCmd = "cd '$wslHere' && ${envPrefix}./build.sh"
    if ($NoPackage) { $wslCmd += ' --no-package' }
    wsl bash -lc $wslCmd
    exit $LASTEXITCODE
}

$neoRoot = Find-NeoRoot
if (-not $neoRoot) {
    throw "PeteGollan's Neo6502-programs checkout not found. Set NEO_C_ROOT or run scripts/setup-upstream.ps1."
}

Write-Host "Using upstream: $neoRoot"
$extraArgs = @()
if ($env:MC_EXTRA_FLAGS) { $extraArgs = @($env:MC_EXTRA_FLAGS -split '\s+') }
& $cl65.Source `
    --lib-path (Join-Path $neoRoot 'Neo6502_nonelib') `
    --lib-path (Join-Path $neoRoot 'Neo6502_libs') `
    -I (Join-Path $neoRoot 'Neo6502inc') `
    --static-locals -t none -C (Join-Path $here 'neo6502.cfg') -O --cpu 65c02 `
    $extraArgs `
    -m (Join-Path $here 'mc.map') `
    -o (Join-Path $here 'mc.nee') `
    ($sources | ForEach-Object { Join-Path $here $_ }) `
    (Join-Path $neoRoot 'Neo6502_libs\api.lib')
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Built $(Join-Path $here 'mc.nee')"
if ($NoPackage) { exit 0 }

$execzip = $env:NEO_EXECZIP
if (-not $execzip) {
    foreach ($c in @(
        (Join-Path (Split-Path -Parent $root) 'neo6502\exec.zip'),
        (Join-Path $env:USERPROFILE 'Documents\neo6502\exec.zip')
    )) {
        if (Test-Path $c) { $execzip = (Resolve-Path $c).Path; break }
    }
}
if (-not $execzip -or -not (Test-Path $execzip)) {
    Write-Warning "exec.zip not found; mc.nee is built but not packaged. Set NEO_EXECZIP."
    exit 0
}

Push-Location $here
try {
    & python $execzip 'mc.nee@800' 'run@800' '-omc.neo'
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
finally { Pop-Location }

Write-Host "Packaged $here\mc.neo"
