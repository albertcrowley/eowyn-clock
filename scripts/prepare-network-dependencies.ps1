[CmdletBinding()]
param([string]$ArchiveDirectory = (Join-Path $env:USERPROFILE 'Downloads'))
$ErrorActionPreference = 'Stop'
$workspace = Split-Path $PSScriptRoot -Parent
$python = 'C:\Espressif\tools\python\v5.4.2\venv\Scripts\python.exe'
$packages = @(
    @{ Name = 'esp_hosted'; Version = '2.12.3'; Object = '5b10189e-4225-4348-94f4-86195b72f05f'; Hash = 'BB3F8A28004B90C49658281158813EE1C58ECD73B61D6C640D903D54074FACB5' },
    @{ Name = 'esp_wifi_remote'; Version = '0.16.1'; Object = '836d36ef-24cc-4f90-bb94-019f1c39958b'; Hash = 'D7B52E22A7F1402F05BA6F88D22E32FCD35AA5AF9D1D0406FF9E4F0C857A83FE' }
)
foreach ($package in $packages) {
    $archiveName = "espressif__$($package.Name)-v$($package.Version).zip"
    $archive = Join-Path $ArchiveDirectory $archiveName
    $destination = Join-Path $workspace ".tools\network-deps\$($package.Name)-$($package.Version)"
    if (-not (Test-Path -LiteralPath $archive)) {
        $archive = Join-Path $workspace ".tools\$archiveName"
        Invoke-WebRequest -UseBasicParsing -Uri "https://components.espressif.com/api/downloads/?object_type=component&object_id=$($package.Object)" -OutFile $archive
    }
    if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne $package.Hash) {
        throw "Archive checksum mismatch: $archive"
    }
    & $python -c 'import sys, zipfile; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])' $archive $destination
    if ($LASTEXITCODE -ne 0) { throw "Extraction failed: $archiveName" }
}
