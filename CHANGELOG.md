# Changelog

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
