[CmdletBinding()]
param([switch]$LocalDependencies, [switch]$NetworkSelfTest)
$ErrorActionPreference = 'Stop'
$workspace = Split-Path $PSScriptRoot -Parent
. "$PSScriptRoot\activate-sdk.ps1"
$env:PYTHONIOENCODING = 'utf-8'
$env:GIT_CONFIG_COUNT = '3'
$env:GIT_CONFIG_KEY_0 = 'safe.directory'
$env:GIT_CONFIG_VALUE_0 = $env:IDF_PATH.Replace('\', '/')
$env:GIT_CONFIG_KEY_1 = 'safe.directory'
$env:GIT_CONFIG_VALUE_1 = "$($env:GIT_CONFIG_VALUE_0)/*"
$env:GIT_CONFIG_KEY_2 = 'safe.directory'
$env:GIT_CONFIG_VALUE_2 = $workspace.Replace('\', '/')
$env:CCACHE_DIR = Join-Path $workspace '.tools\ccache'
$env:IDF_COMPONENT_CACHE_PATH = Join-Path $workspace '.tools\component-cache'
$localValue = 'OFF'
$testValue = 'OFF'
if ($NetworkSelfTest) { $testValue = 'ON' }
if ($LocalDependencies) { $env:IDF_COMPONENT_MANAGER = '0'; $localValue = 'ON' }
else { $env:IDF_COMPONENT_MANAGER = '1' }
Push-Location $workspace
try {
    & python "$env:IDF_PATH\tools\idf.py" "-DCLOCK_USE_LOCAL_WIFI_DEPS=$localValue" "-DCLOCK_NETWORK_SELF_TEST=$testValue" build
    if ($LASTEXITCODE -ne 0) { throw 'Firmware build failed.' }
} finally { Pop-Location }
