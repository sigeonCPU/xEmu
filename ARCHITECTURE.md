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

`fetch8()` reads through the bus at the physical address of `CS:IP`, then increments IP modulo 65,536. `fetch16()` makes two successive byte fetches and assembles a little-endian word. If the first byte is at `CS:FFFF`, it obtains the second from `CS:0000`. Fetch is a functional model of the instruction stream. Hardware prefetch and cycle timing are outside the current model. A MOV that modifies a subsequent instruction is observed by the next fetch from RAM; this is functional interpreter behavior, not an emulation of the hardware prefetch queue.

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

### 8086 effective addresses

`calculate_effective_address_8086(const FetchedModRM&, const Registers8086&)` takes the already decoded operand and reads the existing register file. It throws `std::invalid_argument` for a register operand and returns `EffectiveAddress8086` for a memory operand. The result preserves the 16-bit offset, selected segment register, 16-bit segment value and 20-bit physical address.

| R/M | Memory address form | Default segment |
| --- | --- | --- |
| `000` | BX + SI | DS |
| `001` | BX + DI | DS |
| `010` | BP + SI | SS |
| `011` | BP + DI | SS |
| `100` | SI | DS |
| `101` | DI | DS |
| `110` with MOD `01` or `10` | BP | SS |
| `110` with MOD `00` | `DirectAddress16` | DS |
| `111` | BX | DS |

The address form selects the default segment even when BP contains zero. `FetchedModRM::displacement_value()` supplies zero for a missing displacement, a signed value for `Disp8` and the full word for `Disp16`. The sum of the registers and displacement wraps modulo 65,536. For `DirectAddress16`, the displacement word supplies the entire offset. The calculation then passes the segment and wrapped offset to `physical_address_8086()`, producing a value from `0x00000` to `0xFFFFF`.

Memory operands retain either the fetched ModR/M representation or a separate 16-bit moffs offset until execution; moffs always defaults to DS and has no ModR/M byte. Immediate byte and word operands retain their fetched values; the existing address calculator supplies the logical `segment:offset` and physical address. BP-based forms select SS, all other forms select DS. Segment overrides remain unsupported.

For memory words, each byte is translated separately using the original segment and a 16-bit offset. The second byte uses the offset plus one modulo 65,536. Both physical addresses wrap at 20 bits. The stack primitives use the same rule. Physical bus word operations have no segment context. A segmented word at 1000:FFFF uses 1FFFFh and 10000h, while a physical bus word at 1FFFFh uses 1FFFFh and 20000h. Operand reads precede destination writes, so address registers and overlapping byte registers use the original state.

### Segment-register MOV

`8C` copies a segment register to `r/m16`. `8E` loads ES, SS or DS from `r/m16`. The ModR/M REG field selects the segment, while R/M uses the ordinary word GPR or memory encoding. Both opcodes have length two, three or four bytes according to displacement size.

| ModR/M REG | Segment | `8C` source | `8E` destination |
| --- | --- | --- | --- |
| `000` | ES | Supported | Supported |
| `001` | CS | Supported | Unsupported |
| `010` | SS | Supported | Supported |
| `011` | DS | Supported | Supported |
| `100`–`111` | Unsupported | Unsupported | Unsupported |

`Operand16` holds `SegmentRegister` as a distinct alternative and the shared `Mov16` path reads and writes `Registers8086` directly. For memory sources, MOV resolves the address and reads the complete word before writing the destination. `MOV DS, [BX]` reads using the old DS and `MOV SS, [BP]` reads using the old SS. Later instructions and stack primitives use the updated segment. Segment loads store the raw 16-bit value and preserve all FLAGS, including IF and TF.

The unsupported forms return `UnsupportedOpcode` with a segment-encoding diagnostic. The step restores its starting IP and preserves the remaining CPU state and RAM. The run stops before later instructions and excludes the rejected step from its count. This is an emulator diagnostic with no guest exception delivery. Undocumented segment aliases and MOV to CS are outside the 0.0.2 model.

The [1979 Intel manual](https://www.ardent-tool.com/CPU/docs/Intel/808x/manuals/9800722-03_alt.pdf#page=47) describes deferred interrupt recognition through the instruction after MOV or POP to a segment register. [Revision notes](https://www.pcjs.org/documents/manuals/intel/8086/) report exceptions on early parts. Interrupt delivery and the exact revision policy remain future work. No IF or TF bits are cleared to approximate that delay.

### Fetch, decode and execute

1. `Cpu8086::step()` records the starting CS, IP and physical address. If the CPU is already halted, it returns `AlreadyHalted` before any memory read.
2. It fetches one opcode from RAM. `decode_8086()` identifies the operation and fetches any ModR/M, displacement or immediate bytes via the CPU fetch API. The decoded operation has typed operands and a byte length. MOV operands distinguish byte and word registers, segment registers and byte and word memory. Immediate forms retain their existing typed values. The decoder only advances IP during operand fetch.
3. The interpreter applies the decoded operation. Opcodes `88-8B` transfer register and memory operands. `8C` and `8E` transfer segment operands. `A0-A3` transfer between the accumulator and DS:moffs. `C6/C7` transfer an immediate to r/m for ModR/M extension /0. `B0–B7` and `B8–BF` write a register, `90` executes NOP, and `F4` sets the halted state after fetch has advanced IP. A completed HLT returns `HaltInstruction` and counts as an executed instruction. Together these forms cover 30 primary opcodes.

`StepResult` carries the status, starting addresses, optional opcode, decoded instruction and the original instruction bytes captured before execution. The trace formatter uses those bytes and decoded operands even when a MOV overwrites its own instruction. The current maximum instruction length and byte buffer are six bytes; immediate memory destinations include BYTE or WORD in the trace. `executed()` is true for ordinary execution and HLT. `length()` returns zero when the step executes no instruction. For an unsupported opcode, the result retains the fetched opcode, `step()` restores the starting IP even after wraparound, and the rest of the CPU state and RAM are preserved. Unsupported C6/C7 extensions /1 through /7 also restore IP and preserve state; they are not modeled as a hardware exception or undocumented alias. `UnsupportedOpcode` is an xEmu diagnostic stop. The core delivers no guest exception for it.

`run(max_instructions)` repeats `step()` within a budget of successfully executed instructions. It reports `HaltInstruction`, `AlreadyHalted`, `UnsupportedOpcode`, or `InstructionLimit`, along with the executed count and the last step if one was attempted. HLT on the final permitted step reports `HaltInstruction`. A zero budget returns `InstructionLimit` without calling `step()`, including on an already halted CPU. The budget is a host control measured in instructions. It does not model CPU cycles.

The CLI demo uses an optional `run()` observer to print each executed instruction from its fetched opcode and decoded operands, including HLT. It uses a 64-instruction budget and reports success when the program executes HLT. Its load address and initial CS:IP apply only in demo mode.

## Planned

- **Instruction decoding and execution:** extend the existing ModR/M operand support and add prefixes, opcode groups, arithmetic flags and instruction-specific stack behavior.
- **Memory Bus:** extend the existing 8086 RAM bus for future address widths and mappings as needed.
- **I/O Bus:** route guest port accesses.
- **Virtual Machine:** coordinate CPU, buses and devices.
- **Device Emulation:** model hardware needed by guests, including future firmware integration.
- **Frontend:** expand the current CLI and eventually provide a graphical interface.

Hardware interrupts, exceptions, BIOS, guest OS support and machine-wide reset belong to future work. The project currently targets functional emulation.

## Binary loading and debugger

`load_binary(path, ram, address)` validates the regular file and its size before allocating a bounded buffer, reads the complete file, rechecks the length on the open stream, then calls `Ram::load` once. Failure leaves RAM unchanged. Length checks cannot guarantee a consistent snapshot during concurrent writes of the same size.

The CLI uses Windows wide arguments for paths. It checks the translated entry address against the loaded range. The debugger retains the initial byte buffer for restart, owns session statistics, and uses the same CPU and trace formatter as the demo. CPU reset preserves RAM and session statistics. Restart resets both, reinstates the original image and restores the configured entry. The instruction budget bounds each debugger command. Session counter overflow stops the debugger with internal error 5. Execution continues beyond the loaded image if the guest reaches other RAM. The image bounds only constrain initial entry.

Task 13 exercises these components together. See [instruction support](docs/instruction-support.md) and the [hardware audit](docs/audit-0.0.2.md) for word accesses and prefetch limitations.
