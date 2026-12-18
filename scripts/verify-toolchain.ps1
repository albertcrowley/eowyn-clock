[CmdletBinding()]
param([switch]$SkipVendorDownload)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$workspace = Split-Path $PSScriptRoot -Parent
$vendor = Join-Path $workspace '.vendor\elecrow'
$smoke = Join-Path $workspace '.tools\smoke-test'
$repo = 'https://github.com/Elecrow-RD/CrowPanel-Advanced-10.1inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen.git'

if (-not $SkipVendorDownload) {
    if (-not (Test-Path -LiteralPath $vendor)) {
        New-Item -ItemType Directory -Force -Path (Split-Path $vendor -Parent) | Out-Null
        & git clone --depth 1 --filter=blob:none --sparse $repo $vendor
        if ($LASTEXITCODE -ne 0) { throw 'Elecrow example checkout failed.' }
    }
    & git -C $vendor sparse-checkout set example/V1.2/idf-code
    if ($LASTEXITCODE -ne 0) { throw 'Elecrow V1.2 example download failed.' }
    if (-not (Test-Path -LiteralPath (Join-Path $vendor 'example\V1.2\idf-code'))) {
        throw 'Expected V1.2 examples were not found in the vendor repository.'
    }
    & git -C $vendor rev-parse HEAD
    if ($LASTEXITCODE -ne 0) { throw 'Cannot read vendor revision.' }
}

if (-not (Test-Path -LiteralPath $smoke)) {
    Copy-Item -LiteralPath (Join-Path $env:IDF_PATH 'examples\get-started\hello_world') -Destination $smoke -Recurse
}
Push-Location $smoke
try {
    $configured = (Test-Path -LiteralPath 'sdkconfig') -and
        (Select-String -LiteralPath 'sdkconfig' -Pattern '^CONFIG_IDF_TARGET="esp32p4"$' -Quiet)
    if (-not $configured) {
        & python (Join-Path $env:IDF_PATH 'tools\idf.py') set-target esp32p4
        if ($LASTEXITCODE -ne 0) { throw 'ESP32-P4 target configuration failed.' }
    }
    & python (Join-Path $env:IDF_PATH 'tools\idf.py') build
    if ($LASTEXITCODE -ne 0) { throw 'ESP32-P4 smoke build failed.' }
}
finally { Pop-Location }
