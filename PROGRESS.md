# Progress

## 0.0.2 Pre-Alpha

Task 14 — [Independent technical and hardware audit](docs/audit-0.0.2.md) passed. The original segmented word rule is retained. Comparisons covered 65,121 MOV records and 29,756 stack primitive cases from hardware datasets. Trace formatting and bounds, test freshness, temporary file isolation and debugger checks were corrected. Fresh Debug, Release and Release MSVC AddressSanitizer builds each passed 20/20 CTest with 276 named scenarios, zero /W4 warnings and no ASan diagnostics. All seven NASM examples matched their expected outcomes. The technical gate is READY for release preparation.

Task 13 integration adds 22 named scenarios, for 273 per configuration. Fresh Debug, Release and Release MSVC AddressSanitizer builds passed 20/20 CTest each; after adding the IP wrap case, the integration test passed again in all three. Fresh builds produced no MSVC /W4 warnings or ASan diagnostics. All seven NASM examples were assembled and executed in all three configurations; the unsupported example intentionally exits 3. Ninja rebuilt dependent sources after the ModR/M header timestamp changed. The NASM integration example executes 32 instructions including HLT. See [instruction support](docs/instruction-support.md) and [audit preparation](docs/audit-preparation-0.0.2.md).

Task 8 — ModR/M Decoder provides a pure 8086 byte decoder and a stream reader that uses the existing CPU fetch API. The decoder identifies register and memory forms, separates direct addresses from BP-based forms and preserves both raw displacement bits and the interpreted value.

Fresh Debug, Release and Release AddressSanitizer builds passed 15/15 CTest tests each, up from 14. The new suite adds 10 named scenarios, for 220 per configuration, and separately iterates all 256 ModR/M bytes and all 256 `disp8` encodings. MSVC `/W4` reported zero warnings. Both standard builds ran `--version`, `--demo` and the NASM-built `hello8086.bin`. Ninja rebuilt both ModR/M translation units after a header timestamp change under localized MSVC.

Task 9 — Effective Address Calculation resolves all 8086 ModR/M memory forms with default DS/SS selection. It preserves the logical segment and offset alongside the translated 20-bit physical address, using the wrapped 16-bit offset for translation.

Fresh Debug, Release and Release AddressSanitizer builds passed 16/16 CTest tests each with 230 named scenarios and zero MSVC `/W4` warnings. The 10 new scenarios include all 256 ModR/M encodings and 768 displacement cases across three forms. Both standard builds passed `--version`, `--demo` and the NASM-built `hello8086.bin`. A header timestamp change triggered recompilation of the address calculation source and its tests under localized MSVC.

Task 10 - MOV Register & Memory adds opcodes 88-8B, typed register and memory operands, segmented byte/word RAM accesses, original instruction bytes in traces and `memory8086`. BP-based addresses use SS; other forms use DS. Word offsets wrap within the segment, and physical addresses wrap at 20 bits. Self-modifying code is fetched directly from RAM without hardware prefetch emulation.

Fresh Debug, Release and Release AddressSanitizer builds passed 17/17 CTest tests each, up from 16, with 235 named scenarios and zero MSVC /W4 warnings in the fresh builds. The new suite separately executes all 1024 opcode/ModR/M combinations and checks the entire RAM image for each. NASM 3.02 assembled all four examples; the new example and debugger produced the expected state.

Task 11 - MOV Immediate & Direct Address adds A0-A3 DS:moffs transfers and C6/C7 /0 immediate transfers to register or memory. Other C6/C7 extensions stop diagnostically, with IP and state preserved. Instruction trace stores up to six original bytes.

Fresh Debug, Release and Release AddressSanitizer builds passed 18/18 CTest tests each, with 241 named scenarios and zero MSVC /W4 warnings. The new suite separately checks all 512 C6/C7 opcode/ModR/M combinations: 64 supported and 448 unsupported. NASM 3.02 assembled all five examples; `immediate8086` uses all six new opcodes and produces the expected debugger state.

Task 12 - MOV Segment Registers adds `8C` for ES, CS, SS and DS sources and `8E` for ES, SS and DS destinations. Segment registers are distinct word operands in the shared MOV implementation. Memory loads read through the old DS or SS before updating the destination. Segment MOV preserves FLAGS. Unsupported segment codes and MOV to CS stop with `UnsupportedOpcode`, restore IP and preserve CPU state and RAM. The stop delivers no guest exception.

Fresh Debug, Release and Release MSVC AddressSanitizer builds passed 19/19 CTest tests each, with 251 named scenarios and zero MSVC /W4 warnings. The 10 new scenarios include a separate exhaustive matrix of 512 segment MOV combinations. For `8C`, 128 execute and 128 stop diagnostically. For `8E`, 96 execute and 160 stop diagnostically. The suite checks old and new DS/SS addressing, offset and physical wrapping, wrapped instruction fetch, stack primitives and original trace bytes after self-modification. NASM 3.02 assembled all six examples. `segments8086` halts after 18 instructions with the documented register values and memory words, and debugger restart restores its initial state.

The execution core supports documented forms of 30 primary opcodes and stops with `UnsupportedOpcode` for the other 226. C6/C7 support only /0. Segment override prefixes remain future work. The Interrupts & I/O Bus milestone will address 8086/8088 interrupt recognition delays after segment loads, including revision differences.

Task 15 — Release preparation finalized the version and packaging for all seven examples. Fresh Debug, Release and ASan builds passed 20/20 CTest tests each, with 276 named scenarios, zero MSVC warnings and no ASan diagnostics. The normal x64 Release links the static CRT and imports KERNEL32.dll. The release archive and its checksum are generated under `build/releases`.

## 0.0.1 Pre-Alpha

Task 7 — First Public Release: published on GitHub as `v0.0.1-pre-alpha`. MIT copyright is 2026 sigeonCPU.

- Fresh Debug and Release builds passed 14/14 CTest tests each, with 210 scenarios per configuration and zero /W4 warnings.
- A Release ASan build passed 14/14 after restoring /EHsc in the validation flags. The initial ASan runs omitted /EHsc and failed temporary-file cleanup during exception handling.
- Release is x64, links the MSVC CRT statically and imports KERNEL32.dll. The executable is 317440 bytes.
- All three NASM examples were assembled. The ZIP was extracted under a path with spaces and Cyrillic. Version, help, demo, all examples, debugger, file list and SHA-256 were checked.
- Task 6 passed its independent technical audit. Its publication assessment records the state at that time. See [the historical audit](docs/audit-0.0.1.md).
## Earlier milestones

- Task 0 and Task 0.1: environment setup completed, reported PASS.
- Task 1 — Project Foundation: complete.
- Task 2 — Memory System: complete. Added RAM, a separate 8086 memory bus, segment translation, CLI status and memory tests.
- Task 3 — Intel 8086 Core passed. Added encoded general, byte and segment register access, normalized FLAGS, CPU-only reset to `FFFF:0000` (physical `0xFFFF0`), halted state, instruction fetch and stack primitives. The CLI reports the initial CPU state.
- Task 4 — Instruction Decoder & Execution passed. The interpreter executes all 18 supported opcodes across register-immediate MOV, NOP and HLT. `step()` and bounded `run()` return structured results. Unsupported opcodes preserve the starting IP and remain visible in the result.
- Debug and Release both configured and rebuilt cleanly with MSVC and Ninja. All 15 compilation commands in each configuration used `/W4` and produced zero warnings.
- All 11 CTest tests passed in each configuration. The native test programs covered 76 named scenarios (20 memory, 10 register, 8 FLAGS, 17 CPU core and 21 execution). The 6 CLI cases bring the total to 82 scenarios per configuration.
- Both executables ran directly with no arguments, `--demo`, `--help`, `--version`, an unknown argument and an extra argument. The demo printed five executed instructions and exited successfully after HLT. NASM 3.02 independently assembled the exact bytes `B8 34 12 BB 78 56 B4 AB 90 F4`.

Task 5 and Task 5.1 — Binary Loader & Debugger: validation complete. Clean Debug and Release builds have zero MSVC /W4 warnings and pass 14/14 CTest tests in each configuration. The original 82 scenarios remain; 11 loader, 49 CLI/integration and 49 synchronized debugger checks bring the total to 191 scenarios per configuration (previously 13 tests and 115 scenarios). The active debugger test changes and deletes the source file between commands and verifies restart against the original in-memory bytes, entry, halted state, statistics and execution. Exclusive Windows sharing verifies the loader's open failure and unchanged RAM. CLI tests cover exit codes 0–4; code 5 is an internal-error fallback and is not intentionally induced.

Coverage review: loader range, empty, missing, directory, exclusive-open failure, Unicode names and atomic failure; CLI argument boundaries, duplicate and incompatible options, Unicode paths, tracing and exit codes; debugger commands, budgets, invalid input, EOF, RAM boundaries, reset, restart, stopped CPUs and independent sessions are automated. All three NASM examples were also assembled and executed separately; their equivalent machine bytes are covered by automatic tests. The existing CPU suite checks all 18 supported and 238 unsupported opcodes. An error occurring during the actual file read after a successful open was not safely and deterministically injected; source review confirms that a failed complete read throws before `Ram::load`. That review is not a runtime test. Clearing unrelated modified RAM on restart cannot be induced through the current read-only debugger and supported instruction set; source review confirms `ram.clear()` precedes reload.
