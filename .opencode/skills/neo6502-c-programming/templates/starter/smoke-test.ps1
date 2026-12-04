$ErrorActionPreference = 'Stop'
& (Join-Path $PSScriptRoot '..\..\scripts\neo_c_smoke.ps1') `
    (Join-Path $PSScriptRoot 'main.neo') `
    -Expect 'Neo6502 C starter', 'Firmware API: 1.0.0', 'Console: 53x30' `
    -WorkDir (Join-Path $env:TEMP 'neo-c-test3')
exit $LASTEXITCODE
