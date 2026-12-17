param([string]$Executable, [string]$TempDir)
$ErrorActionPreference = 'Stop'
$count = 0
function Check([bool]$condition, [string]$name) { if (-not $condition) { throw "Failed: $name" }; $script:count++ }
function Run([string[]]$Arguments, [string]$Commands = '') {
    $start = [Diagnostics.ProcessStartInfo]::new()
    $start.FileName = $Executable
    # These test arguments include spaces and empty strings, no embedded quotes or trailing slashes.
    $start.Arguments = '"' + ($Arguments -join '" "') + '"'
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardInput = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $proc = [Diagnostics.Process]::Start($start)
    try {
        $stdout = $proc.StandardOutput.ReadToEndAsync()
        $stderr = $proc.StandardError.ReadToEndAsync()
        $proc.StandardInput.Write($Commands)
        $proc.StandardInput.Close()
        if (-not $proc.WaitForExit(10000)) { throw "Process timeout: $Arguments" }
        $script:code = $proc.ExitCode
        $script:out = $stdout.Result + $stderr.Result
        if ($code -eq 0 -and $stderr.Result) { throw $stderr.Result }
    } finally {
        if (-not $proc.HasExited) { $proc.Kill(); [void]$proc.WaitForExit(5000) }
        $proc.Dispose()
    }
}

$TempDir = [IO.Path]::GetFullPath((Join-Path $TempDir ([Guid]::NewGuid().ToString('N'))))
[IO.Directory]::CreateDirectory($TempDir) | Out-Null
try {
    $good = Join-Path $TempDir (([string][char]0x0442) + ([char]0x0435) + ([char]0x0441) + ([char]0x0442) + ' ' + ([char]0x03A9) + ' space.bin')
    $bad = Join-Path $TempDir 'unsupported.bin'
    $empty = Join-Path $TempDir 'empty.bin'
    [IO.File]::WriteAllBytes($good, [byte[]](0xB8,0x34,0x12,0xBB,0x78,0x56,0xB4,0xAB,0x90,0xF4))
    [IO.File]::WriteAllBytes($bad, [byte[]](0xB8,0x34,0x12,0x40,0xF4))
    [IO.File]::WriteAllBytes($empty, [byte[]]@())
    Run @('--run',$good); Check ($code -eq 0 -and $out -match 'AX=AB34' -and $out -match 'Instructions executed: 5') 'run Unicode'
    Run @('--run',$good,'--trace'); Check ($code -eq 0 -and $out -match 'MOV AX, 0x1234' -and $out -match 'HLT') 'trace'
    Run @('--run',$good,'--load-address','20000','--cs','2000','--ip','0'); Check ($code -eq 0 -and $out -match 'CS=2000') 'custom entry'
    Run @('--run',$good,'--cs','2000'); Check ($code -eq 1) 'entry mismatch'
    foreach ($v in @('-1','100000','xyz','0x','FFFFFFFFFFFFFFFFFFFFFFFF','12z')) { Run @('--run',$good,'--load-address',$v); Check ($code -eq 1) "invalid address $v" }
    Run @('--run',$good,'--max-instructions','0'); Check ($code -eq 1) 'zero limit'
    Run @('--run',$good,'--max-instructions','10000001'); Check ($code -eq 1) 'large limit'
    Run @('--run',$good,'--cs','--trace'); Check ($code -eq 1) 'option in place of a missing value'
    Run @('--run',$good,'--debug',$bad); Check ($code -eq 1) 'mixed modes'
    Run @('--run',$bad); Check ($code -eq 3 -and $out -match 'Unsupported opcode: 40' -and $out -match '1000:0003' -and $out -match 'Instructions executed: 1') 'unsupported'
    Run @('--run',$good,'--max-instructions','1'); Check ($code -eq 4 -and $out -match 'Instruction limit') 'limit'
    Run @('--run',$empty); Check ($code -eq 2) 'empty'
    Run @('--run',(Join-Path $TempDir 'missing')); Check ($code -eq 2) 'missing'
    Run @('--run',$TempDir); Check ($code -eq 2) 'directory'
    Run @('--run',$good,'--load-address','FFFFF'); Check ($code -eq 2) 'overflow'
    [IO.File]::WriteAllBytes((Join-Path $TempDir 'one.bin'), [byte[]](0xF4))
    Run @('--run',(Join-Path $TempDir 'one.bin'),'--load-address','FFFFF','--cs','FFFF','--ip','F'); Check ($code -eq 0) 'last byte'
    $commands = "help`nregs`nflags`nstep`nstep 2`nstatus`nmem 10000 10`nrun`nstep`nreset`nstatus`nrestart`nstatus`nrun 1`nmem FFFFF 2`nstep 999999999999999999999`nunknown`n`nquit`n"
    Run @('--debug',$good,'--max-instructions','10') $commands
    Check ($code -eq 0 -and $out -match 'MOV AX, 0x1234' -and $out -match 'Already halted' -and $out -match 'CS:IP: FFFF:0000' -and $out -match 'Session instructions: 0' -and $out -match 'unknown command' -and $out -match 'invalid command arguments') 'debug sequence'
    Run @('--debug',$bad) "run`nstatus`nstep`nrestart`nstatus`nquit`n"
    Check ($code -eq 0 -and ([regex]::Matches($out,'Unsupported opcode: 40')).Count -eq 2 -and $out -match 'Session instructions: 0') 'unsupported debug restart'
    Run @('--debug',$good) ''
    Check ($code -eq 0 -and $out -eq 'xemu> ') 'EOF'
    $regsFile = Join-Path $TempDir 'registers.bin'
    [IO.File]::WriteAllBytes($regsFile, [byte[]](0xB8,0x11,0x11,0xB9,0x22,0x22,0xBA,0x33,0x33,0xBB,0x44,0x44,0xBC,0x55,0x55,0xBD,0x66,0x66,0xBE,0x77,0x77,0xBF,0x88,0x88,0xB0,1,0xB1,2,0xB2,3,0xB3,4,0xB4,5,0xB5,6,0xB6,7,0xB7,8,0xF4))
    Run @('--run',$regsFile,'--trace'); Check ($code -eq 0 -and $out -match 'AX=0501 CX=0602 DX=0703 BX=0804 SP=5555 BP=6666 SI=7777 DI=8888' -and $out -match 'Instructions executed: 17' -and $out -match 'MOV BH, 0x08') 'register example'
    Run @('--run',$good,'--cs','0FFF','--ip','10'); Check ($code -eq 0 -and $out -match 'CS=0FFF' -and $out -match 'IP=001A') 'independent entry'
    Run @('--debug',$good) "step`nquit`n"
    $first = $out
    $firstCode = $code
    Run @('--debug',$good) "status`nquit`n"
    $second = $out
    $secondCode = $code
    Check ($firstCode -eq 0 -and $secondCode -eq 0 -and $first -match 'MOV AX' -and $second -match 'Session instructions: 0' -and $second -match 'CS:IP: 1000:0000') 'independent sessions'
    foreach ($option in @('--cs','--ip')) {
        foreach ($value in @('10000','FFFFFFFFFFFFFFFFFFFFFFFF','-1','1z')) {
            Run @('--run',$good,$option,$value); Check ($code -eq 1) "reject $option $value"
        }
    }
    foreach ($option in @('--load-address','--cs','--ip','--max-instructions')) {
        Run @('--run',$good,$option); Check ($code -eq 1) "missing $option"
    }
    foreach ($limitValue in @('-1','1z','FFFFFFFFFFFFFFFFFFFFFFFF','999999999999999999999')) {
        Run @('--run',$good,'--max-instructions',$limitValue); Check ($code -eq 1) "invalid instruction limit $limitValue"
    }
    Run @('--run',$good,'--cs','1000','--cs','1000'); Check ($code -eq 1) 'duplicate option'
    Run @('--run',$good,'--trace','--trace'); Check ($code -eq 1) 'duplicate trace'
    Run @('--debug',$good,'--trace'); Check ($code -eq 1) 'trace incompatible with debug'
    Run @('--demo','--run',$good); Check ($code -eq 1) 'demo incompatible with run'
    Run @('--debug',$bad) "run`nrun`nstep`nstatus`nquit`n"
    Check ($code -eq 0 -and ([regex]::Matches($out,'Unsupported opcode: 40')).Count -eq 3 -and $out -match 'CS:IP: 1000:0003' -and $out -match 'Session instructions: 1') 'repeated unsupported does not advance'
    Run @('--debug',$good) "mem 10000`nquit`n"
    Check ($code -eq 0 -and $out -match '10000: B8 34 12 BB 78 56 B4 AB 90 F4 00 00 00 00 00 00') 'default memory count'
    foreach ($mode in @('--run','--debug')) {
        Run @($mode); Check ($code -eq 1) "missing file $mode"
        Run @($mode,''); Check ($code -eq 1) "empty filename $mode"
    }
    Run @('--run',$good,'--ip','A'); Check ($code -eq 1) 'entry one byte past image'
    Run @('--run',$good,'--ip','9','--max-instructions','1'); Check ($code -eq 0 -and $out -match 'Stop reason: HLT' -and $out -match 'IP=000A') 'entry at final HLT and exact limit'
    Run @('--run',$good,'--load-address','0','--cs','0xFFFF','--ip','0X10','--max-instructions','10000000','--trace')
    Check ($code -eq 0 -and $out -match '\[FFFF:0010\] B8 34 12' -and $out -match 'IP=001A') 'wrapped entry with maximum allowed budget'
    $loop = Join-Path $TempDir 'nop.bin'
    [IO.File]::WriteAllBytes($loop, [byte[]](@(0x90) * 65536))
    Run @('--run',$loop,'--max-instructions','65537')
    Check ($code -eq 4 -and $out -match 'Instructions executed: 65537\r?\n' -and $out -match 'IP=0001') 'budget survives IP wrap'
    Write-Output "$count task 5 scenarios passed"
} finally {
    foreach ($file in [IO.Directory]::GetFiles($TempDir)) { [IO.File]::Delete($file) }
    [IO.Directory]::Delete($TempDir)
}
