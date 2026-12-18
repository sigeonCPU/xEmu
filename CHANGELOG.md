# Changelog

## [0.0.2 Pre-Alpha — ModR/M & Memory Operands] - 2026-12-18

### Added

- 8086 ModR/M effective addresses with signed disp8, 16-bit displacement and default DS/SS selection.
- Register and memory MOV, immediate MOV, accumulator direct memory MOV and segment-register transfers.
- Expanded instruction tracing, four additional NASM examples, integration tests and the instruction support matrix.

- Standalone 8086 ModR/M decoding and displacement fetch for future memory operands. The component recognizes register and memory forms, direct addressing, and all displacement sizes.
- Exhaustive tests for all 256 ModR/M bytes and all 256 `disp8` values, with additional word, wrapping and state preservation tests.
- Standalone effective address calculation for 8086 ModR/M memory forms, including default DS/SS selection, 16-bit offset wrapping and 20-bit physical translation. The result retains the logical `segment:offset` for future memory accesses.
- Address calculation tests for all 256 ModR/M bytes and all 256 `disp8` encodings across three address forms, including segment selection, wrapping and state preservation.

- MOV register/memory forms 88-8B, including segmented word wrapping, preserved instruction bytes in traces, and the `memory8086` NASM example.
- Execution coverage for all 1024 opcode/ModR/M combinations, self-modification, word boundaries and IP wrapping.

- MOV A0-A3 accumulator/moffs and C6/C7 /0 immediate-to-r/m forms; unsupported group extensions stop diagnostically.
- Six-byte instruction traces, all 512 C6/C7 combinations and the `immediate8086` example.
- Segment-register MOV forms 8C and 8E, with separate segment operands and source addresses resolved before segment loads take effect. Unsupported segment codes and MOV to CS stop diagnostically.
- Exhaustive tests for the 512 segment MOV ModR/M combinations and the `segments8086` NASM example.

- Task 13 integration example, cross-component checks and audit preparation.
- [Task 14 hardware audit](docs/audit-0.0.2.md), address boundary regressions and preservation checks for all 512 writable FLAGS patterns across the 30 supported primary opcodes.

### Fixed

- Trace addresses are consistently hexadecimal on ordinary output streams. Instruction byte capture and formatting check the six-byte buffer bounds.
- The test script rebuilds before running CTest and fails on an empty suite. Integration tests isolate their files and verify memory separately after reset and restart. MOV matrices start each case with fresh state.

### Changed

- The interpreter supports forms of 30 primary opcodes. Subsequent instruction fetches see RAM writes immediately; hardware prefetch is not modeled.

### Validation

- 20 CTest tests and 276 named scenarios per configuration in Debug, Release and ASan.
- Zero compiler warnings in the independent audit.
- 94,877 published hardware records compared successfully in each independent audit pass.

## [0.0.1-pre-alpha] - 2026-12-17

### Added

- Initial custom Intel 8086 interpreter with registers, FLAGS, reset, fetch and stack primitives.
- 1 MiB RAM, segmented translation and a 20-bit memory bus.
- MOV immediate to byte and word registers, NOP and HLT.
- Single stepping, bounded execution, tracing and the built-in demo.
- Flat binary loader, console debugger and three NASM examples.
- CMake presets, build scripts and tests.

### Fixed

- Independent audit fixes for stack offset wrapping, binary read validation, empty filenames and debugger counter overflow.
- Corrected localized MSVC header tracking with Ninja and aligned presets with CMake 3.24.
- Expanded opcode, register, FLAGS, addressing, loader and CLI checks.

### Testing

- Task 7 clean Debug, Release and Release AddressSanitizer builds passed 14/14 CTest tests each, covering 210 scenarios per configuration. Debug and Release produced zero MSVC /W4 warnings. The historical independent audit is in [docs/audit-0.0.1.md](docs/audit-0.0.1.md).

### Known Limitations

- Partial Intel 8086 instruction coverage. No BIOS, interrupts, peripherals, guest OS, GUI or cycle-accurate timing.
