# xEmu

xEmu is an independent experimental x86 PC emulator written from scratch in C++20. Its initial implementation focuses on the Intel 8086 instruction set and a modular emulation architecture.

## Current development status

**0.0.2 Pre-Alpha (WIP) — ModR/M & Memory Operands.** Only a small subset of Intel 8086 instructions is implemented. xEmu has no guest operating system support, BIOS, graphical frontend, or virtual hardware devices beyond the memory system. It does not use QEMU, Bochs, or another ready-made CPU engine.

This project is unrelated to the similarly named [original Xbox emulator](https://xemu.app/).

## Implemented features

- A custom Intel 8086 interpreter with registers, FLAGS, reset, instruction fetch and stack primitives
- 1 MiB RAM, 20-bit physical addressing and segmented addressing
- Fetch–decode–execute, single stepping and bounded execution
- 8086 ModR/M decoding and displacement fetch for register and memory instructions
- Effective address calculation for 8086 memory operands, with default DS/SS selection and 20-bit physical translation
- Flat binary loading, instruction tracing and an interactive console debugger
- Seven NASM examples

## Supported CPU instructions

| Opcode | Instruction |
| --- | --- |
| 88 | MOV r/m8, r8 |
| 89 | MOV r/m16, r16 |
| 8A | MOV r8, r/m8 |
| 8B | MOV r16, r/m16 |
| 8C | MOV r/m16, Sreg (ES, CS, SS, DS) |
| 8E | MOV Sreg, r/m16 (ES, SS, DS) |
| A0-A3 | MOV accumulator, moffs / MOV moffs, accumulator |
| C6 /0 | MOV r/m8, imm8 |
| C7 /0 | MOV r/m16, imm16 |
| B0–B7 | MOV r8, imm8 |
| B8–BF | MOV r16, imm16 |
| 90 | NOP |
| F4 | HLT |

These forms cover 30 primary opcodes. The other 226 stop execution with `UnsupportedOpcode`. C6/C7 support only the /0 extension. The moffs form contains a 16-bit DS offset and has no ModR/M byte. Immediate memory destinations are displayed with BYTE or WORD, and the longest supported instructions are six bytes. Memory operands default to SS for BP-based addresses and DS otherwise. Word accesses wrap the 16-bit offset within the segment before translating each byte, and physical addresses wrap at 20 bits.

For segment MOV, ModR/M REG codes `000`, `001`, `010` and `011` select ES, CS, SS and DS. Codes `100`–`111` and attempts to load CS stop with `UnsupportedOpcode`, preserve CPU state and RAM, and leave IP at the start of the instruction. A memory source is read using the old DS or SS before the destination segment changes. Segment MOV preserves FLAGS, including IF and TF. Interrupt inhibition after segment loads is deferred to the Interrupts & I/O Bus milestone. See [architecture](ARCHITECTURE.md#segment-register-mov).

## System requirements

The binary targets Windows x64. Building requires MSVC C++ x64, the Windows SDK, CMake 3.24 or newer, Ninja and PowerShell. NASM is required only to assemble the examples. Release builds link the MSVC runtime statically and still use Windows system DLLs.

## Quick start

Extract the release ZIP and open PowerShell in its directory.

~~~powershell
./xEmu.exe --version
./xEmu.exe --demo
./xEmu.exe --run examples/hello8086.bin --trace
./xEmu.exe --debug examples/hello8086.bin
~~~

## Building from source

~~~powershell
./scripts/build.ps1 Debug
./scripts/test.ps1 Debug
./scripts/build.ps1 Release
./scripts/test.ps1 Release
~~~

The build scripts initialize the MSVC environment in the current process when needed. Build outputs are under `build/`.

## Running binary programs

~~~powershell
./build/release/xEmu.exe --run ./build/examples/hello8086.bin --trace
~~~

The loader accepts nonempty flat binaries. Options include `--load-address HEX`, `--cs HEX`, `--ip HEX` and `--max-instructions N`. The default load address is 10000h and entry is 1000:0000. The entry must lie within the loaded image. Execution may continue outside the image in RAM.

Exit codes are 0 for HLT or normal debugger exit, 1 for invalid arguments or entry, 2 for load errors, 3 for unsupported opcodes, 4 for instruction limits and 5 for internal errors.

## Interactive debugger

Run `xEmu.exe --debug <file>`. Commands are `help`, `regs`, `flags`, `step [N]`, `run [N]`, `mem ADDRESS [COUNT]`, `reset`, `restart`, `status` and `quit`. Counts are decimal and addresses hexadecimal. Reset preserves RAM; restart restores the original image and session statistics.

## NASM examples

~~~powershell
./scripts/build-examples.ps1
~~~

Use `-NasmPath` if NASM is installed outside the default search locations. The examples are `hello8086`, `registers8086`, `memory8086`, `immediate8086`, `segments8086`, `integration8086` and `unsupported`. The unsupported example intentionally stops with exit code 3. See [example commands and expected results](examples/README.md).

## Architecture

The CLI hosts a CPU interpreter backed by a memory bus and RAM. The decoder, execution, loader and debugger are separate components. See [ARCHITECTURE.md](ARCHITECTURE.md).

## Testing

After configuring with the build script, run `./scripts/test.ps1 Debug` or `./scripts/test.ps1 Release`. The test script rebuilds the selected preset and requires a nonempty test suite. Tests exercise every primary opcode, 1024 opcode/ModR/M combinations for 88–8B, 512 for C6/C7, 512 for 8C/8E, every ModR/M byte and every signed `disp8` encoding. See the [0.0.2 audit](docs/audit-0.0.2.md) for hardware comparisons and limitations.

## Roadmap

**0.0.2 Pre-Alpha — ModR/M & Memory Operands** now includes the planned segment-register MOV forms. See [ROADMAP.md](ROADMAP.md) and [PROGRESS.md](PROGRESS.md).

## Known limitations

No guest OS, BIOS, interrupts, peripherals, GUI, cycle-accurate timing or complete 8086 compatibility. DOS, Windows and Linux guest programs are unsupported. Flat binaries are interpreted as raw bytes. Instructions fetch directly from RAM, so self-modified subsequent instructions are visible immediately; hardware prefetch is not modeled. Segment override prefixes and other MOV forms are not yet implemented.

## License

[MIT](LICENSE), Copyright (c) 2026 sigeonCPU.

See the [instruction support matrix](docs/instruction-support.md) and [audit history](docs/README.md).
