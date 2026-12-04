# Build a Neo6502 cc65 program from Windows PowerShell.
#
# If cl65.exe is on PATH it is used directly.  Otherwise the script calls
# build.sh inside WSL (cc65 built in WSL is the common setup).
#
# Usage:
#   .\build.ps1
#   $env:NEO_C_ROOT = 'C:\path\to\Neo6502-programs'; .\build.ps1
#   $env:NEO_EXECZIP = 'C:\path\to\exec.zip'; .\build.ps1

$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot

function Find-NeoRoot {
    if ($env:NEO_C_ROOT) { return $env:NEO_C_ROOT }
    $skill = (Resolve-Path (Join-Path $here '..\..')).Path
    $candidates = @(
        (Join-Path $skill 'vendor\Neo6502-programs'),
        (Join-Path $env:USERPROFILE '.local\share\neo6502-c\Neo6502-programs')
    )
    foreach ($c in $candidates) {
        if (Test-Path (Join-Path $c 'Neo6502_nonelib')) { return $c }
    }
    return $null
}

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
    wsl bash -lc "cd '$wslHere' && ${envPrefix}./build.sh"
    exit $LASTEXITCODE
}

$root = Find-NeoRoot
if (-not $root) {
    throw "PeteGollan's Neo6502-programs checkout not found. Set NEO_C_ROOT or run scripts/setup-upstream.ps1."
}

Write-Host "Using upstream: $root"
& $cl65.Source `
    --lib-path (Join-Path $root 'Neo6502_nonelib') `
    --lib-path (Join-Path $root 'Neo6502_libs') `
    -I (Join-Path $root 'Neo6502inc') `
    --static-locals -t none -C (Join-Path $here 'neo6502.cfg') -O --cpu 65c02 `
    -m (Join-Path $here 'main.map') `
    -o (Join-Path $here 'main.nee') `
    (Join-Path $here 'main.c') `
    (Join-Path $here 'neo6502_api.c') `
    (Join-Path $root 'Neo6502_libs\api.lib')
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$execzip = $env:NEO_EXECZIP
if (-not $execzip) {
    $skill = (Resolve-Path (Join-Path $here '..\..')).Path
    foreach ($c in @(
        (Join-Path $skill '..\..\..\..\neo6502\exec.zip'),
        (Join-Path $env:USERPROFILE 'Documents\neo6502\exec.zip')
    )) {
        if (Test-Path $c) { $execzip = (Resolve-Path $c).Path; break }
    }
}
if (-not $execzip -or -not (Test-Path $execzip)) {
    Write-Warning "exec.zip not found; main.nee is built but not packaged. Set NEO_EXECZIP."
    exit 0
}

Push-Location $here
try {
    & python $execzip 'main.nee@800' 'run@800' '-omain.neo'
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
finally { Pop-Location }

Write-Host "Packaged $here\main.neo"
