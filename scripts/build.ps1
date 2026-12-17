param([ValidateSet('Debug','Release')][string]$Configuration = 'Debug')
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/Initialize-Msvc.ps1"
$root = Split-Path $PSScriptRoot -Parent
$preset = $Configuration.ToLowerInvariant()
Push-Location $root
try {
    & cmake --preset $preset
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & cmake --build --preset $preset
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
} finally { Pop-Location }
