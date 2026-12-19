[CmdletBinding()]
param(
    [ValidateSet('run', 'build', 'test')][string]$Action = 'run',
    [string]$ToolchainBin,
    [string]$LvglPath
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$workspace = Split-Path $PSScriptRoot -Parent
$tools = Join-Path $workspace '.tools'
$build = Join-Path $workspace 'simulator\build'

function Find-Tool([string]$Name, [string[]]$Candidates) {
    $command = Get-Command $Name -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }
    foreach ($candidate in $Candidates) {
        if (Test-Path -LiteralPath $candidate) { return $candidate }
    }
    throw "$Name was not found. Install CMake/Ninja and a MinGW Windows compiler, or provide -ToolchainBin."
}

if (-not $ToolchainBin) {
    $compiler = Get-Command gcc.exe -ErrorAction SilentlyContinue
    if ($compiler) {
        $ToolchainBin = Split-Path $compiler.Source -Parent
    } else {
        $clion = @(Get-ChildItem 'C:\Program Files\JetBrains' -Directory -Filter 'CLion*' -ErrorAction SilentlyContinue |
            Sort-Object Name -Descending)
        foreach ($installation in $clion) {
            $candidate = Join-Path $installation.FullName 'bin\mingw\bin'
            if (Test-Path -LiteralPath (Join-Path $candidate 'gcc.exe')) {
                $ToolchainBin = $candidate
                break
            }
        }
    }
}
if (-not $ToolchainBin) { throw 'A native Windows GCC compiler is required. Pass -ToolchainBin with its bin directory.' }
$gcc = Join-Path $ToolchainBin 'gcc.exe'
$gxx = Join-Path $ToolchainBin 'g++.exe'
if (-not (Test-Path -LiteralPath $gcc) -or -not (Test-Path -LiteralPath $gxx)) {
    throw "gcc.exe and g++.exe are required in $ToolchainBin"
}
$env:PATH = "$ToolchainBin;$env:PATH"
$cmake = Find-Tool 'cmake.exe' @('C:\Espressif\tools\cmake\3.30.2\bin\cmake.exe')
$ninja = Find-Tool 'ninja.exe' @('C:\Espressif\tools\ninja\1.12.1\ninja.exe')

if (-not $LvglPath) {
    $LvglPath = Join-Path $workspace 'managed_components\lvgl__lvgl'
    if (-not (Test-Path -LiteralPath (Join-Path $LvglPath 'lvgl.h'))) {
        $LvglPath = Join-Path $tools 'simulator\lvgl-9.2.2'
        if (-not (Test-Path -LiteralPath (Join-Path $LvglPath 'lvgl.h'))) {
            $archive = 'C:\Espressif\tools\components\lvgl\lvgl\9.2.2\lvgl__lvgl-v9.2.2.zip'
            if (Test-Path -LiteralPath $archive) {
                Expand-Archive -LiteralPath $archive -DestinationPath $LvglPath -Force
            } else {
                $parent = Split-Path $LvglPath -Parent
                New-Item -ItemType Directory -Force -Path $parent | Out-Null
                $archive = Join-Path $parent 'lvgl-9.2.2.zip'
                [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
                Invoke-WebRequest -UseBasicParsing -Uri 'https://github.com/lvgl/lvgl/archive/refs/tags/v9.2.2.zip' -OutFile $archive
                Expand-Archive -LiteralPath $archive -DestinationPath $parent -Force
            }
        }
    }
}
$LvglPath = (Resolve-Path -LiteralPath $LvglPath).Path

& $cmake -S (Join-Path $workspace 'simulator') -B $build -G Ninja `
    "-DCMAKE_MAKE_PROGRAM=$ninja" "-DCMAKE_C_COMPILER=$gcc" "-DCMAKE_CXX_COMPILER=$gxx" `
    "-DLVGL_SOURCE_DIR=$LvglPath" '-DCMAKE_BUILD_TYPE=Debug'
if ($LASTEXITCODE -ne 0) { throw 'Simulator configuration failed.' }
& $cmake --build $build --parallel ([Math]::Min([Environment]::ProcessorCount, 8))
if ($LASTEXITCODE -ne 0) { throw 'Simulator build failed.' }

if ($Action -eq 'test') {
    & (Join-Path (Split-Path $cmake -Parent) 'ctest.exe') --test-dir $build --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw 'Simulator tests failed.' }
} elseif ($Action -eq 'run') {
    Start-Process -FilePath (Join-Path $build 'eowyn-clock-simulator.exe') -WorkingDirectory $build -WindowStyle Normal
}
