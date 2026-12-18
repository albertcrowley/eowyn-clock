[CmdletBinding()]
param([switch]$SkipEditor)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
Set-StrictMode -Version Latest
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
if (-not [Environment]::Is64BitProcess) { throw 'Run this in 64-bit PowerShell.' }

$workspace = Split-Path $PSScriptRoot -Parent
$tools = Join-Path $workspace '.tools'
$eim = Join-Path $tools 'eim-v0.23.4.exe'
$sdk = Join-Path $tools 'espressif'
New-Item -ItemType Directory -Force -Path $tools | Out-Null

function Get-Download([string]$Url, [string]$Destination) {
    Write-Host "Downloading $Url"
    Invoke-WebRequest -UseBasicParsing -Uri $Url -OutFile "$Destination.partial"
    Move-Item -LiteralPath "$Destination.partial" -Destination $Destination -Force
}

if (-not (Test-Path -LiteralPath $eim)) {
    Get-Download 'https://github.com/espressif/idf-im-ui/releases/download/v0.23.4/eim-cli-windows-x64-v0.23.4.exe' $eim
}
$expectedHash = '9e64ca9903ff0480cc3a6a121e001012f063e42025c9d02de489a5f6b0a7f65c'
if ((Get-FileHash -LiteralPath $eim -Algorithm SHA256).Hash -ne $expectedHash) {
    throw "Installer checksum mismatch: $eim"
}

Push-Location $workspace
try {
    Write-Host 'Installing ESP-IDF 5.4.2, ESP32-P4/C6 toolchains, and missing prerequisites.'
    & $eim --log-file (Join-Path $tools 'eim-install.log') --do-not-track true install -i v5.4.2 -t esp32p4,esp32c6 -p $sdk -a true
    if ($LASTEXITCODE -ne 0) { throw "ESP-IDF installation failed ($LASTEXITCODE)." }

    . (Join-Path $PSScriptRoot 'activate-sdk.ps1')
    & (Join-Path $PSScriptRoot 'verify-toolchain.ps1')

    if (-not $SkipEditor) {
        $editor = Join-Path $tools 'vscode'
        $code = Join-Path $editor 'bin\code.cmd'
        if (-not (Test-Path -LiteralPath $code)) {
            $archive = Join-Path $tools 'vscode.zip'
            Get-Download 'https://update.code.visualstudio.com/latest/win32-x64-archive/stable' $archive
            Expand-Archive -LiteralPath $archive -DestinationPath $editor -Force
        }
        New-Item -ItemType Directory -Force -Path (Join-Path $editor 'data') | Out-Null
        & $code --install-extension espressif.esp-idf-extension
        if ($LASTEXITCODE -ne 0) { throw 'ESP-IDF editor extension installation failed.' }
        & $code --install-extension ms-vscode.cpptools
        if ($LASTEXITCODE -ne 0) { throw 'C/C++ editor extension installation failed.' }
    }
    Write-Host 'Setup and ESP32-P4 hello_world build passed. No hardware has been flashed.'
    Write-Host 'Open the development shell: .\scripts\dev-shell.ps1'
    Write-Host 'Open the editor: .\.tools\vscode\bin\code.cmd .'
}
finally { Pop-Location }
