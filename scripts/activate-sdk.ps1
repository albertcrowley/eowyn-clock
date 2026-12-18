$ErrorActionPreference = 'Stop'
$registry = Get-Content -LiteralPath 'C:\Espressif\tools\eim_idf.json' -Raw | ConvertFrom-Json
$installation = @($registry.idfInstalled | Where-Object { $_.name -eq 'v5.4.2' })
if ($installation.Count -ne 1) { throw 'Expected one ESP-IDF v5.4.2 installation.' }
$previousSync = $env:EIM_SKIP_REGISTRY_SYNC
$env:EIM_SKIP_REGISTRY_SYNC = '1'
try { . $installation[0].activationScript }
finally { $env:EIM_SKIP_REGISTRY_SYNC = $previousSync }
$gitBin = Join-Path $installation[0].idfToolsPath 'git\cmd'
if (Test-Path -LiteralPath (Join-Path $gitBin 'git.exe')) {
    $env:PATH = "$gitBin;$env:PATH"
}
$localCompiler = Join-Path (Split-Path $PSScriptRoot -Parent) '.tools\riscv-toolchain\riscv32-esp-elf\bin'
if (Test-Path -LiteralPath (Join-Path $localCompiler 'riscv32-esp-elf-gcc.exe')) {
    $env:PATH = "$localCompiler;$env:PATH"
}
