if(CASE STREQUAL "banner")
    set(args)
    string(CONCAT expected
        "xEmu v${VERSION} ${LABEL}\nOpen-source x86 PC Emulator\n\n"
        "Host: Windows x64\nEngine: Interpreter (initial)\n"
        "Guest CPU: Intel 8086 (partial)\nRAM: 1024 KiB\n"
        "Address bus: 20-bit\nStatus: Binary Execution & Debugger\n\nCPU State:\n"
        "AX=0000 BX=0000 CX=0000 DX=0000\n"
        "SP=0000 BP=0000 SI=0000 DI=0000\n"
        "CS=FFFF DS=0000 SS=0000 ES=0000\n"
        "IP=0000 FLAGS=F002\nReset vector: 0xFFFF0\nHalted: No\n")
elseif(CASE STREQUAL "help")
    set(args --help)
    string(CONCAT expected
        "Usage: xEmu [--help | --version | --demo | --run <file> [options] | --debug <file> [options]]\n"
        "  --help     Show this help message\n"
        "  --version  Show version information\n"
        "  --demo     Run the built-in 8086 program\n"
        "  --run <file>   Execute a flat binary\n"
        "  --debug <file> Start interactive debugger\n"
        "  Options: --load-address HEX --cs HEX --ip HEX --max-instructions N [--trace (run only)]\n")
elseif(CASE STREQUAL "version")
    set(args --version)
    set(expected "xEmu v${VERSION} ${LABEL}\n")
elseif(CASE STREQUAL "unknown")
    set(args --unknown)
elseif(CASE STREQUAL "extra")
    set(args --help extra)
elseif(CASE STREQUAL "demo")
    set(args --demo)
    string(CONCAT expected
        "[1000:0000] B8 34 12  MOV AX, 0x1234\n"
        "[1000:0003] BB 78 56  MOV BX, 0x5678\n"
        "[1000:0006] B4 AB     MOV AH, 0xAB\n"
        "[1000:0008] 90        NOP\n"
        "[1000:0009] F4        HLT\n\n"
        "Execution result:\n"
        "AX=AB34 BX=5678 CX=0000 DX=0000\n"
        "CS=1000 IP=000A FLAGS=F002\n"
        "Instructions executed: 5\n"
        "Halted: Yes\n"
        "Stop reason: HLT\n")
else()
    message(FATAL_ERROR "Unknown test case: ${CASE}")
endif()
execute_process(COMMAND "${EXECUTABLE}" ${args} RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 10)
string(REPLACE "\r\n" "\n" out "${out}")
string(REPLACE "\r\n" "\n" err "${err}")
if(CASE STREQUAL "unknown" OR CASE STREQUAL "extra")
    if(NOT result STREQUAL "1" OR NOT out STREQUAL "" OR NOT err STREQUAL "Error: invalid arguments. Use --help for usage.\n")
        message(FATAL_ERROR "Unexpected error behavior: result=${result}, stdout=${out}, stderr=${err}")
    endif()
elseif(NOT result STREQUAL "0" OR NOT out STREQUAL expected OR NOT err STREQUAL "")
    message(FATAL_ERROR "Unexpected behavior: result=${result}, stdout=${out}, stderr=${err}")
endif()
