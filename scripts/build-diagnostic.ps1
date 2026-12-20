[CmdletBinding()]
param([Parameter(Mandatory)][ValidateSet('wifi_probe', 'provision_storage')][string]$Project)
$ErrorActionPreference = 'Stop'
$workspace = Split-Path $PSScriptRoot -Parent
. "$PSScriptRoot\activate-sdk.ps1"
$env:PYTHONIOENCODING = 'utf-8'
$env:IDF_COMPONENT_MANAGER = '0'
$env:GIT_CONFIG_COUNT = '3'
$env:GIT_CONFIG_KEY_0 = 'safe.directory'
$env:GIT_CONFIG_VALUE_0 = $env:IDF_PATH.Replace('\', '/')
$env:GIT_CONFIG_KEY_1 = 'safe.directory'
$env:GIT_CONFIG_VALUE_1 = "$($env:GIT_CONFIG_VALUE_0)/*"
$env:GIT_CONFIG_KEY_2 = 'safe.directory'
$env:GIT_CONFIG_VALUE_2 = $workspace.Replace('\', '/')
$env:CCACHE_DIR = Join-Path $workspace '.tools\ccache'
Push-Location (Join-Path $workspace "diagnostics\$Project")
try {
    & python "$env:IDF_PATH\tools\idf.py" build
    if ($LASTEXITCODE -ne 0) { throw 'Diagnostic build failed.' }
} finally { Pop-Location }
