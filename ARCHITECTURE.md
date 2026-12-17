# Architecture

## Implemented

The CLI frontend displays project information and the initial state of a `Cpu8086` backed by `MemoryBus` and `Ram`, runs flat binaries and hosts an interactive debugger. The `--demo` mode loads and executes a built-in binary. `xemu_core` supplies the core components and CLI output. CMake writes the version into a generated header. Release uses the static MSVC CRT; Debug retains the DLL CRT.

### Memory system

`Ram` owns dynamically allocated, zero-initialized bytes (1 MiB by default). Direct byte access and array loading are bounds checked and throw `std::out_of_range` on invalid ranges. Loads validate the complete range before writing, do not wrap, and allow empty input at addresses through `size()` inclusive. `clear()` fills storage with zeros.

`MemoryBus` refers to a `Ram` instance that must outlive it and contain at least 1 MiB. It masks each byte address with `0xFFFFF`. Word accesses use two byte operations in little-endian order, including unaligned and wrapping accesses. `physical_address_8086` converts a 16-bit segment and offset using `((segment << 4) + offset) & 0xFFFFF`. The CPU handles IP and SP arithmetic. Direct loading bypasses bus wrapping. The current bus models 8086 address width. A20 gating, device mapping and wider buses are future work.

### Intel 8086 core

`Cpu8086` owns `Registers8086`, `Flags8086`, a 16-bit IP and the halted state. It borrows a `MemoryBus` that must outlive the CPU. Multiple CPUs can share the same bus while retaining independent processor state. Copying or moving a bus or CPU keeps its original reference binding. Keep the backing RAM and bus alive at stable locations, with the required RAM capacity. A copied RAM owns independent storage. A future aggregate owning all three objects must rebind references or disable copying and moving.

The register file stores eight words in ModR/M order (AX, CX, DX, BX, SP, BP, SI, DI) and four segment words in encoding order (ES, CS, SS, DS). Byte codes 0–3 select AL, CL, DL and BL. Codes 4–7 select AH, CH, DH and BH. Byte reads and writes use masks and shifts on the corresponding words. An invalid register identifier throws `std::out_of_range`.

`Flags8086` normalizes full writes with `(value & 0x0FD5) | 0xF002`. The writable bits are CF, PF, AF, ZF, SF, TF, IF, DF and OF. Bit 1 and bits 12–15 always read as one. Bits 3 and 5 always read as zero. Individual flag operations preserve every other bit and throw `std::out_of_range` for an invalid flag identifier. The current instruction forms preserve FLAGS in full.

Construction calls `reset()`. The core sets `CS=FFFF`, `IP=0000` and `FLAGS=F002`, clears the other segment registers and halted state, and starts at physical address `0xFFFF0`. Clearing all eight general registers is xEmu's reproducibility policy for values that real 8086 hardware need not initialize to zero. CPU reset preserves RAM.

`fetch8()` reads through the bus at the physical address of `CS:IP`, then increments IP modulo 65,536. `fetch16()` makes two successive byte fetches and assembles a little-endian word. If the first byte is at `CS:FFFF`, it obtains the second from `CS:0000`. Fetch is a functional model of the instruction stream. Hardware prefetch and cycle timing are outside the current model.

`push16()` decrements SP by two before writing a word at `SS:SP`. `pop16()` reads a word at `SS:SP` before incrementing SP by two. Both SP arithmetic and the offset of the second byte wrap modulo 65,536. The CPU translates each byte separately. A word at `1234:FFFF` uses `1234:FFFF` and `1234:0000`. A word at `FFFF:000F` uses physical addresses `FFFFF` and `00000` through 20-bit wrapping. Direct bus word operations have no segment context. These primitives do not implement stack opcodes.

### 8086 ModR/M decoder

`decode_modrm_8086(byte)` is a pure function that returns `DecodedModRM` with the raw MOD, REG and R/M fields, the effective address form and the displacement kind. `operand_kind()` reports register or memory, and `displacement_size()` gives the number of extra stream bytes. The opcode will determine how to interpret REG and register-mode R/M.

| MOD | R/M operand | Displacement |
| --- | --- | --- |
| `00` | Memory, with `110` selecting `DirectAddress16` | None, except two bytes for the direct address |
| `01` | Memory, with `110` selecting BP | One signed byte |
| `10` | Memory, with `110` selecting BP | One 16-bit displacement |
| `11` | Register code | None |

`fetch_modrm_8086(cpu)` reads the ModR/M byte and its displacement from CS:IP through `fetch8()` and `fetch16()`, advancing only IP. `FetchedModRM` preserves the raw displacement bits. Its `displacement_value()` returns zero for an absent displacement, −128 through 127 for `Disp8`, and 0 through 65,535 for `Disp16` and `DirectAddress16`.

The standalone decoder is infrastructure for future instruction decoding. Operand address calculation and segment selection are pending. `step()` and `run()` still execute the four forms listed below.

### Fetch, decode and execute

1. `Cpu8086::step()` records the starting CS, IP and physical address. If the CPU is already halted, it returns `AlreadyHalted` before any memory read.
2. It fetches one opcode from RAM. `decode_8086()` identifies the operation and fetches the required immediate via `fetch8()` or `fetch16()`. The decoded operation has typed operands and a byte length. The decoder only advances IP during operand fetch.
3. The interpreter applies the decoded operation. Opcodes `B0–B7` and `B8–BF` write a register, `90` executes NOP, and `F4` sets the halted state after fetch has advanced IP. A completed HLT returns `HaltInstruction` and counts as an executed instruction.

`StepResult` carries the status, starting addresses, optional opcode and optional decoded instruction. `executed()` is true for ordinary execution and HLT. `length()` returns zero when the step executes no instruction. For an unsupported opcode, the result retains the fetched opcode, `step()` restores the starting IP even after wraparound, and the rest of the CPU state and RAM are preserved. `UnsupportedOpcode` is an xEmu diagnostic stop. The core delivers no guest exception for it.

`run(max_instructions)` repeats `step()` within a budget of successfully executed instructions. It reports `HaltInstruction`, `AlreadyHalted`, `UnsupportedOpcode`, or `InstructionLimit`, along with the executed count and the last step if one was attempted. HLT on the final permitted step reports `HaltInstruction`. A zero budget returns `InstructionLimit` without calling `step()`, including on an already halted CPU. The budget is a host control measured in instructions. It does not model CPU cycles.

The CLI demo uses an optional `run()` observer to print each executed instruction from its fetched opcode and decoded operands, including HLT. It uses a 64-instruction budget and reports success when the program executes HLT. Its load address and initial CS:IP apply only in demo mode.

## Planned

- **Instruction decoding and execution:** use the standalone ModR/M decoder for future memory operands and add prefixes, opcode groups, arithmetic flags and instruction-specific stack behavior.
- **Memory Bus:** extend the existing 8086 RAM bus for future address widths and mappings as needed.
- **I/O Bus:** route guest port accesses.
- **Virtual Machine:** coordinate CPU, buses and devices.
- **Device Emulation:** model hardware needed by guests, including future firmware integration.
- **Frontend:** expand the current CLI and eventually provide a graphical interface.

Hardware interrupts, exceptions, BIOS, guest OS support and machine-wide reset belong to future work. The project currently targets functional emulation.

## Binary loading and debugger

`load_binary(path, ram, address)` validates the regular file and its size before allocating a bounded buffer, reads the complete file, rechecks the length on the open stream, then calls `Ram::load` once. Failure leaves RAM unchanged. Length checks cannot guarantee a consistent snapshot during concurrent writes of the same size.

The CLI uses Windows wide arguments for paths. It checks the translated entry address against the loaded range. The debugger retains the initial byte buffer for restart, owns session statistics, and uses the same CPU and trace formatter as the demo. CPU reset preserves RAM and session statistics. Restart resets both, reinstates the original image and restores the configured entry. The instruction budget bounds each debugger command. Session counter overflow stops the debugger with internal error 5. Execution continues beyond the loaded image if the guest reaches other RAM. The image bounds only constrain initial entry.
