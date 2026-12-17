param([string]$NasmPath, [string]$OutputDirectory)
$ErrorActionPreference = 'Stop'
if (-not $NasmPath) {
    $cmd = Get-Command nasm.exe -ErrorAction SilentlyContinue
    if ($cmd) { $NasmPath = $cmd.Source }
    else {
        $candidates = @("${env:ProgramFiles}/NASM/nasm.exe", "${env:ProgramFiles(x86)}/NASM/nasm.exe", "$env:LOCALAPPDATA/bin/NASM/nasm.exe", "$env:LOCALAPPDATA/Programs/NASM/nasm.exe", 'C:/nasm/nasm.exe')
        $NasmPath = $candidates | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
    }
}
if (-not $NasmPath -or -not (Test-Path -LiteralPath $NasmPath -PathType Leaf)) { throw 'NASM executable not found; specify -NasmPath.' }
$root = Split-Path $PSScriptRoot -Parent
$out = if ($OutputDirectory) { $OutputDirectory } else { Join-Path $root 'build/examples' }
New-Item -ItemType Directory -Force -Path $out | Out-Null
foreach ($name in @('hello8086', 'registers8086', 'unsupported', 'memory8086', 'immediate8086', 'segments8086', 'integration8086')) {
    & $NasmPath -f bin (Join-Path $root "examples/$name.asm") -o (Join-Path $out "$name.bin")
    if ($LASTEXITCODE -ne 0) { throw "NASM failed for $name ($LASTEXITCODE)." }
    Write-Host "Built $name.bin"
}
