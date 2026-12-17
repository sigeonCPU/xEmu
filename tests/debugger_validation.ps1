param([Parameter(Mandatory=$true)][string]$Executable)
$ErrorActionPreference = 'Stop'
$dir = Join-Path ([IO.Path]::GetTempPath()) ('xemu-debug-' + [Guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($dir) | Out-Null
$file = Join-Path $dir 'program.bin'
$original = [byte[]](0xB8,0x34,0x12,0x90,0xF4)
$count = 0
$proc = $null
function Check([bool]$value, [string]$name) { if (-not $value) { throw "Failed: $name" }; $script:count++ }
function Prompt {
    $buffer = New-Object char[] 1
    $output = New-Object System.Text.StringBuilder
    $watch = [Diagnostics.Stopwatch]::StartNew()
    while (-not $output.ToString().EndsWith('xemu> ')) {
        $task = $proc.StandardOutput.ReadAsync($buffer, 0, 1)
        $remaining = 10000 - [int]$watch.ElapsedMilliseconds
        if ($remaining -le 0 -or -not $task.Wait($remaining)) { throw "Debugger prompt timeout; output: $output" }
        if ($task.Result -eq 0) { throw "Debugger exited before prompt; output: $output" }
        [void]$output.Append($buffer[0])
    }
    return $output.ToString()
}
function Send([string]$command) { $proc.StandardInput.WriteLine($command); $proc.StandardInput.Flush(); return Prompt }
try {
    [IO.File]::WriteAllBytes($file,$original)
    $start = New-Object Diagnostics.ProcessStartInfo
    $start.FileName = $Executable
    $start.Arguments = '--debug "' + $file + '" --load-address 20000 --cs 1FFF --ip 10 --max-instructions 2'
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardInput = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $proc = [Diagnostics.Process]::Start($start)
    $stderr = $proc.StandardError.ReadToEndAsync()
    $out = Prompt
    Check ($out -eq 'xemu> ') 'initial load and prompt'
    $out = Send 'help'; Check ($out -match 'step \[N\]' -and $out -match 'restart') 'help'
    $out = Send 'regs'; Check ($out -match 'AX=0000' -and $out -match 'CS=1FFF' -and $out -match 'IP=0010' -and $out -match 'FLAGS=F002') 'regs'
    $out = Send 'flags'; Check ($out -match 'CF=0 PF=0 AF=0 ZF=0 SF=0 TF=0 IF=0 DF=0 OF=0') 'flags'
    $out = Send ''; Check ($out -eq 'xemu> ') 'empty input'
    $out = Send 'unknown'; Check ($out -match 'unknown command') 'unknown'
    foreach ($cmd in @('help x','regs x','flags x','status x','reset x','restart x','quit x','step 1 2','run 1 2','mem 0 1 2','step 0','step -1','step 3','run 3','run 999999999999999999999','step abc','mem xyz','mem 0 0','mem 0 257','mem 100000 1','mem FFFFF 2')) {
        $out = Send $cmd; Check ($out -match 'invalid command arguments') "reject $cmd"
    }
    $out = Send 'status'; Check ($out -match 'Session instructions: 0' -and $out -match '1FFF:0010') 'invalid commands do not execute'
    $out = Send 'mem FFFFF 1'; Check ($out -match 'FFFFF: 00') 'last RAM byte'
    $out = Send 'mem FFF00 256'; Check ($out -match '^FFF00:( 00){256}\r?\nxemu> $') 'exact maximum dump'
    $out = Send 'mem 20000 5'; Check ($out -match '20000: B8 34 12 90 F4') 'loaded bytes'
    $out = Send 'step'; Check ($out -match 'MOV AX, 0x1234' -and $out -match 'Instructions executed: 1') 'single step'
    $out = Send 'step 2'; Check ($out -match 'NOP' -and $out -match 'HLT' -and $out -match 'Instructions executed: 2') 'step N and HLT'
    $out = Send 'status'; Check ($out -match 'Halted: Yes' -and $out -match '1FFF:0015' -and $out -match 'Physical address: 0x20005' -and $out -match 'Session instructions: 3\r?\n') 'halted position and total'
    $out = Send 'run'; Check ($out -match 'Already halted' -and $out -match 'Instructions executed: 0') 'run after HLT'
    $out = Send 'step'; Check ($out -match 'Already halted' -and $out -match 'Instructions executed: 0' -and $out -notmatch 'MOV|NOP|HLT') 'step after HLT'
    [IO.File]::WriteAllBytes($file,[byte[]](0xB8,0x78,0x56,0xF4))
    $out = Send 'restart'; Check ($out -match 'Session restarted') 'restart after modification'
    $out = Send 'status'; Check ($out -match 'Halted: No' -and $out -match 'CS:IP: 1FFF:0010' -and $out -match 'Physical address: 0x20000' -and $out -match 'Session instructions: 0') 'restart restores state'
    $out = Send 'mem 20000 5'; Check ($out -match '20000: B8 34 12 90 F4') 'restart restores original bytes after modification'
    $out = Send 'run'; Check ($out -match 'Instruction limit' -and $out -match 'Instructions executed: 2') 'run default limit'
    $out = Send 'regs'; Check ($out -match 'AX=1234' -and $out -notmatch 'AX=5678') 'original image executes after modification'
    $out = Send 'run 1'; Check ($out -match 'HLT' -and $out -match 'Instructions executed: 1') 'run N completes original image'
    [IO.File]::Delete($file)
    $out = Send 'restart'; Check ($out -match 'Session restarted') 'restart after deletion'
    $out = Send 'mem 20000 5'; Check ($out -match '20000: B8 34 12 90 F4') 'original bytes after deletion'
    $out = Send 'status'; Check ($out -match 'Halted: No' -and $out -match '1FFF:0010' -and $out -match 'Session instructions: 0') 'state after deletion'
    $out = Send 'step 2'; Check ($out -match 'MOV AX, 0x1234' -and $out -match 'NOP') 'original execution after deletion'
    $out = Send 'run'; Check ($out -match 'HLT' -and $out -match 'Instructions executed: 1') 'original program completes after deletion'
    $out = Send 'reset'; Check ($out -match 'CPU reset') 'reset'
    $out = Send 'status'; Check ($out -match 'FFFF:0000' -and $out -match 'Halted: No' -and $out -match 'Session instructions: 3\r?\n') 'reset vector and preserved total'
    $out = Send 'mem 20000 5'; Check ($out -match '20000: B8 34 12 90 F4') 'reset preserves RAM'
    $proc.StandardInput.WriteLine('quit'); $proc.StandardInput.Flush(); $proc.StandardInput.Close()
    Check ($proc.WaitForExit(10000) -and $proc.ExitCode -eq 0 -and $stderr.Result -eq '') 'quit'
    Write-Output "$count debugger validation scenarios passed"
} finally {
    if ($proc) { if (-not $proc.HasExited) { $proc.Kill(); [void]$proc.WaitForExit(5000) }; $proc.Dispose() }
    [IO.File]::Delete($file)
    [IO.Directory]::Delete($dir)
}
