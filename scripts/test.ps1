param([ValidateSet('Debug','Release')][string]$Configuration = 'Debug')
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/Initialize-Msvc.ps1"
$root = Split-Path $PSScriptRoot -Parent
Push-Location $root
try {
    $preset = $Configuration.ToLowerInvariant()
    & cmake --build --preset $preset
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & ctest --preset $preset --no-tests=error
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
} finally { Pop-Location }
