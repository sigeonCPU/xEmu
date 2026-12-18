param([string]$Executable, [string]$TempDir)
$ErrorActionPreference = 'Stop'
$TempDir = Join-Path $TempDir ([Guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($TempDir) | Out-Null
$count = 0
function Check($condition, $name) {
    $script:count++
    if (-not $condition) { throw "FAIL $name" }
    Write-Output "PASS $name"
}
function Image([string]$name, [string]$hex) {
    $path = Join-Path $TempDir $name
    [IO.File]::WriteAllBytes($path, [byte[]]($hex.Split(' ', [StringSplitOptions]::RemoveEmptyEntries) | ForEach-Object { [Convert]::ToByte($_,16) }))
    return $path
}
try {
# Independently recorded NASM encoding; tests run without NASM installed.
$program = Image 'integration.bin' 'B8 00 20 8E D8 B8 00 40 8E D0 B8 00 30 8E C0 BC FE FF BB 00 01 BE 20 00 BF 40 00 BD 00 02 B8 34 12 89 00 8B 08 C6 47 FF AB 8A 57 FF C7 43 10 78 56 8B 53 10 C7 06 00 03 BC 9A A1 00 03 A3 02 03 B4 EF A2 04 03 88 26 05 03 8C 1E 10 03 8C 16 12 03 8C 0E 14 03 8C 06 16 03 8E 06 10 03 89 C1 90 F4'
$out = (& $Executable --run $program --trace | Out-String); $code = $LASTEXITCODE
Check ($code -eq 0 -and $out -match 'Instructions executed: 32' -and $out -match 'AX=EFBC CX=EFBC DX=5678 BX=0100 SP=FFFE BP=0200 SI=0020 DI=0040' -and $out -match 'ES=2000 CS=1000 SS=4000 DS=2000 IP=0061 FLAGS=F002' -and $out -match 'Halted: Yes') 'complete CPU state'
Check (($out -split "`n" | Where-Object { $_ -match '^\[1000:' }).Count -eq 32 -and $out -match 'C7 06 00 03 BC 9A  MOV WORD \[0x0300\], 0x9ABC' -and $out -match 'C6 47 FF AB  MOV BYTE \[BX-0x01\], 0xAB' -and $out -match '8E 06 10 03  MOV ES, \[0x0310\]') 'trace bytes and operands'
$commands = @('help','regs','flags','step','step 2','status','run','regs','mem 200ff 1','mem 20120 2','mem 40250 2','mem 20300 6','mem 20310 8','mem 20306 2','step','run','reset','status','mem 20300 6','restart','status','regs','mem 20300 6','mem 10000 3','run','regs','quit')
$out = ($commands | & $Executable --debug $program | Out-String)
Check ($LASTEXITCODE -eq 0 -and $out -match 'help \| regs \| flags' -and $out -match 'CF=0 PF=0' -and $out -match 'Session instructions: 3\b' -and $out -match 'Instructions executed: 29\b') 'debug commands and continuation'
Check ($out -match '200FF: AB' -and $out -match '20120: 34 12' -and $out -match '40250: 78 56' -and $out -match '20300: BC 9A BC 9A BC EF' -and $out -match '20310: 00 20 00 40 00 10 00 30' -and $out -match '20306: 00 00') 'changed and unchanged memory'
$phases = $out -split 'CPU reset\.|Session restarted\.'
Check ($phases.Count -eq 3 -and $out -match 'CPU reset\.' -and $out -match 'Session restarted\.' -and
    ([regex]::Matches($phases[0],'Stop reason: Already halted')).Count -eq 2 -and
    $phases[0] -match 'AX=EFBC CX=EFBC' -and
    $phases[1] -match 'CS:IP: FFFF:0000' -and $phases[1] -match 'Session instructions: 32\b' -and
    $phases[1] -match '20300: BC 9A BC 9A BC EF' -and
    $phases[2] -match 'CS:IP: 1000:0000' -and $phases[2] -match 'Session instructions: 0\b' -and
    $phases[2] -match 'AX=0000 CX=0000' -and $phases[2] -match '20300: 00 00 00 00 00 00' -and
    $phases[2] -match '10000: B8 00 20' -and $phases[2] -match 'Stop reason: HLT' -and
    $phases[2] -match 'AX=EFBC CX=EFBC') 'halt reset restart and replay'
$out = ('' | & $Executable --debug $program | Out-String)
Check ($LASTEXITCODE -eq 0 -and $out.TrimEnd() -eq 'xemu> xemu>') 'debug EOF'
foreach ($limit in @(1,3,31,32)) {
    $out = (& $Executable --run $program --max-instructions $limit | Out-String); $code = $LASTEXITCODE
    Check (($limit -eq 32 -and $code -eq 0 -and $out -match 'Stop reason: HLT') -or ($limit -lt 32 -and $code -eq 4 -and $out -match "Instructions executed: $limit\b")) "instruction limit $limit"
}
$out = (& $Executable --run $program --load-address 20010 --cs 2000 --ip 10 --trace | Out-String)
Check ($LASTEXITCODE -eq 0 -and $out -match '\[2000:0010\]' -and $out -match 'CS=2000' -and $out -match 'IP=0071') 'nonstandard entry'
$small = Image 'upper.bin' '90 F4'
$out = (& $Executable --run $small --load-address FFFFE --cs FFFF --ip E --trace | Out-String)
Check ($LASTEXITCODE -eq 0 -and $out -match '\[FFFF:000E\]' -and $out -match '\[FFFF:000F\]') 'upper RAM entry'
$wrap = Join-Path $TempDir 'wrap.bin'
$wrapBytes = [byte[]]::new(65536)
$wrapBytes[65535] = 0xB0; $wrapBytes[0] = 0x42; $wrapBytes[1] = 0xF4
[IO.File]::WriteAllBytes($wrap, $wrapBytes)
$out = (& $Executable --run $wrap --ip FFFF --trace | Out-String)
Check ($LASTEXITCODE -eq 0 -and $out -match '\[1000:FFFF\] B0 42\s+MOV AL, 0x42' -and $out -match '\[1000:0001\].*HLT' -and $out -match 'AX=0042') 'instruction fetch across IP boundary'
$ErrorActionPreference = 'Continue'; $out = (& $Executable --run $small --load-address FFFFF --cs FFFF --ip F 2>&1 | Out-String); $ErrorActionPreference = 'Stop'
Check ($LASTEXITCODE -eq 2 -and $out -match 'file does not fit in RAM') 'loader rejects end of RAM crossing'
foreach ($bad in @('00','C6 C8 01','C7 C8 01 00','8C E0','8E C8','8E E0')) {
    $p = Image 'bad.bin' "B8 34 12 BB 78 56 $bad B9 EF BE F4"
    $out = (& $Executable --run $p --trace | Out-String); $code=$LASTEXITCODE
    $opcode = $bad.Split(' ')[0]
    Check ($code -eq 3 -and $out -match "Unsupported opcode: $opcode at 1000:0006" -and $out -match 'Instructions executed: 2' -and $out -match 'AX=1234 CX=0000 DX=0000 BX=5678' -and $out -match 'IP=0006 FLAGS=F002') "diagnostic $bad"
}
$self = Image 'self.bin' 'C6 06 06 00 7F B0 00 F4'
$out = (& $Executable --run $self --load-address 0 --cs 0 --trace | Out-String)
Check ($LASTEXITCODE -eq 0 -and $out -match 'C6 06 06 00 7F  MOV BYTE \[0x0006\], 0x7F' -and $out -match 'B0 7F\s+MOV AL, 0x7F' -and $out -match 'AX=007F') 'self modification trace'
$out = (@('run','mem 5 3','restart','mem 5 3','run','quit') | & $Executable --debug $self --load-address 0 --cs 0 | Out-String)
Check ($LASTEXITCODE -eq 0 -and $out -match '00005: B0 7F F4' -and $out -match '00005: B0 00 F4' -and ([regex]::Matches($out,'Stop reason: HLT')).Count -eq 2) 'self modification restart'
Write-Output "$count task 13 scenarios passed"
} finally {
    foreach ($file in [IO.Directory]::GetFiles($TempDir)) { [IO.File]::Delete($file) }
    [IO.Directory]::Delete($TempDir)
}
