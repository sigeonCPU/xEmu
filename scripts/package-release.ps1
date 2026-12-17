param(
    [string]$ReleaseBuildDir,
    [string]$NasmPath
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
if (-not $ReleaseBuildDir) { $ReleaseBuildDir = Join-Path $root 'build/release' }
$ReleaseBuildDir = (Resolve-Path -LiteralPath $ReleaseBuildDir).Path
$cachePath = Join-Path $ReleaseBuildDir 'CMakeCache.txt'
$exe = Join-Path $ReleaseBuildDir 'xEmu.exe'
foreach ($file in @($cachePath, $exe, 'README.md', 'LICENSE', 'CHANGELOG.md',
    'examples/README.md', 'examples/hello8086.asm', 'examples/registers8086.asm', 'examples/unsupported.asm')) {
    $path = if ([IO.Path]::IsPathRooted($file)) { $file } else { Join-Path $root $file }
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing file: $path" }
}
if (-not (Select-String -LiteralPath $cachePath -Pattern '^CMAKE_BUILD_TYPE:STRING=Release$' -Quiet)) {
    throw 'Expected a single-configuration Release build.'
}
$cmakeText = Get-Content -LiteralPath (Join-Path $root 'CMakeLists.txt') -Raw
if ($cmakeText -notmatch 'project\(xEmu VERSION ([\d.]+) LANGUAGES CXX\)') { throw 'Version not found.' }
$version = $matches[1]
if ($cmakeText -notmatch 'set\(XEMU_VERSION_LABEL "([^"]+)"\)') { throw 'Version label not found.' }
$label = $matches[1]
$actual = & $exe --version
if ($LASTEXITCODE -ne 0 -or $actual -ne "xEmu v$version $label") { throw "Unexpected executable version: $actual" }
& ctest --test-dir $ReleaseBuildDir --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Release tests failed.' }
$name = "xEmu-$version-pre-alpha-win64.zip"
$out = Join-Path $root 'build/releases'
New-Item -ItemType Directory -Path $out -Force | Out-Null
$zip = Join-Path $out $name
$checksum = "$zip.sha256"
if ((Test-Path -LiteralPath $zip) -or (Test-Path -LiteralPath $checksum)) {
    throw 'Release output already exists. Move it to a safe location before packaging again.'
}
$stage = Join-Path $out ('.stage-' + [guid]::NewGuid().ToString('N'))
$exampleDir = Join-Path $stage 'examples'
New-Item -ItemType Directory -Path $exampleDir -Force | Out-Null
Copy-Item -LiteralPath $exe -Destination $stage
foreach ($file in @('README.md', 'LICENSE', 'CHANGELOG.md')) {
    Copy-Item -LiteralPath (Join-Path $root $file) -Destination $stage
}
foreach ($file in @('README.md', 'hello8086.asm', 'registers8086.asm', 'unsupported.asm')) {
    Copy-Item -LiteralPath (Join-Path $root "examples/$file") -Destination $exampleDir
}
& (Join-Path $PSScriptRoot 'build-examples.ps1') -NasmPath $NasmPath -OutputDirectory $exampleDir
foreach ($file in @('hello8086.bin', 'registers8086.bin', 'unsupported.bin')) {
    if (-not (Test-Path -LiteralPath (Join-Path $exampleDir $file) -PathType Leaf)) { throw "Missing $file" }
}
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip
$hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
[IO.File]::WriteAllText($checksum, "$hash  $name" + [Environment]::NewLine, [Text.UTF8Encoding]::new($false))
Write-Host "Archive: $zip"
Write-Host "SHA-256: $hash"
Write-Host "Staging: $stage"
