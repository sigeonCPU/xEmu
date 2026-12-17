param([ValidateSet('Debug','Release')][string]$Configuration = 'Debug')
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/Initialize-Msvc.ps1"
$root = Split-Path $PSScriptRoot -Parent
Push-Location $root
try {
    & ctest --preset $Configuration.ToLowerInvariant()
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
} finally { Pop-Location }
