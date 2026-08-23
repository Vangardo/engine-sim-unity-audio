[CmdletBinding()]
param([switch]$CleanConfigure)

$ErrorActionPreference = 'Stop'
$toolRoot = (Resolve-Path $PSScriptRoot).Path
$buildRoot = Join-Path $toolRoot 'build/headless'
$flexRoot = Join-Path $toolRoot 'ThirdParty/winflexbison-full'
$winFlex = Join-Path $flexRoot 'win_flex.exe'
$winBison = Join-Path $flexRoot 'win_bison.exe'

if ($CleanConfigure -or -not (Test-Path -LiteralPath (Join-Path $buildRoot 'CMakeCache.txt'))) {
    cmake -S $toolRoot -B $buildRoot -G 'Visual Studio 17 2022' -A x64 `
        "-DFLEX_EXECUTABLE=$winFlex" `
        "-DBISON_EXECUTABLE=$winBison"
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed with exit code $LASTEXITCODE" }
}

cmake --build $buildRoot --config Release --target EngineAudioGenerator
if ($LASTEXITCODE -ne 0) { throw "Generator build failed with exit code $LASTEXITCODE" }

Write-Host "Built $(Join-Path $toolRoot 'bin/Release/EngineAudioGenerator.exe')" -ForegroundColor Green
