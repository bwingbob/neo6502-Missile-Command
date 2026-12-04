# Fetch or update PeteGollan's Neo6502-programs cc65 runtime on Windows.
#
# Usage:
#   .\setup-upstream.ps1
#   .\setup-upstream.ps1 -Destination C:\src\Neo6502-programs
#
# Environment:
#   NEO_C_ROOT  destination checkout (used when -Destination is omitted)
#   NEO_C_REPO  git URL

[CmdletBinding()]
param(
    [string]$Destination,
    [string]$Repo = $(if ($env:NEO_C_REPO) { $env:NEO_C_REPO } else { 'https://github.com/PeteGollan/Neo6502-programs.git' })
)

$ErrorActionPreference = 'Stop'
$skill = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not $Destination) {
    $Destination = if ($env:NEO_C_ROOT) { $env:NEO_C_ROOT } else { Join-Path $skill 'vendor\Neo6502-programs' }
}

if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
    throw 'git is required'
}

if (Test-Path (Join-Path $Destination '.git')) {
    Write-Host "Updating $Destination"
    git -C $Destination pull --ff-only
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
} elseif (Test-Path $Destination) {
    throw "$Destination exists but is not a git checkout; remove it or choose another destination"
} else {
    Write-Host "Cloning $Repo into $Destination"
    $parent = Split-Path -Parent $Destination
    if ($parent -and -not (Test-Path $parent)) {
        New-Item -ItemType Directory -Path $parent | Out-Null
    }
    git clone --depth 1 $Repo $Destination
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

foreach ($part in @('Neo6502_nonelib', 'Neo6502_libs', 'Neo6502inc', 'HelloNeo6502-CC65')) {
    if (-not (Test-Path (Join-Path $Destination $part))) {
        throw "checkout is missing $part; upstream layout changed"
    }
}
if (-not (Test-Path (Join-Path $Destination 'Neo6502_nonelib\none.lib'))) {
    throw 'checkout is missing none.lib'
}
if (-not (Test-Path (Join-Path $Destination 'Neo6502_libs\api.lib'))) {
    throw 'checkout is missing api.lib'
}

Write-Host "Ready: $Destination"
Write-Host "Set NEO_C_ROOT='$Destination' before running build.ps1 or build.sh."
