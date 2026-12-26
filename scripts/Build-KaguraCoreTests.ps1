# Kagura 占有表の単体試験（SKSE 本体不要）
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$src = Join-Path $root 'tests\kagura'
$build = Join-Path $src "build\$Configuration"

cmake -S $src -B $build "-DCMAKE_BUILD_TYPE=$Configuration"
cmake --build $build --config $Configuration

$exe = Get-ChildItem $build -Recurse -Filter KaguraReservationTableTests.exe | Select-Object -First 1
if (-not $exe) {
    Write-Error 'KaguraReservationTableTests.exe not found'
}
& $exe.FullName
exit $LASTEXITCODE