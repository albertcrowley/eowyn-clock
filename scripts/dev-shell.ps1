$ErrorActionPreference = 'Stop'
$workspace = Split-Path $PSScriptRoot -Parent
$eim = Join-Path $workspace '.tools\eim-v0.23.4.exe'
if (-not (Test-Path -LiteralPath $eim)) { throw 'Run scripts/setup.ps1 first.' }
Push-Location $workspace
try {
    & powershell -NoProfile -ExecutionPolicy Bypass -NoExit -File (Join-Path $PSScriptRoot 'activate-sdk.ps1')
    if ($LASTEXITCODE -ne 0) { throw 'ESP-IDF shell could not start.' }
}
finally { Pop-Location }
