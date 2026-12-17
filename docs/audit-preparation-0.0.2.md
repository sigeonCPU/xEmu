# 0.0.2 audit preparation

This prepares Task 14; it is not an independent audit or release approval. Version remains 0.0.2 Pre-Alpha (WIP).

## Baseline and changes

0.0.1 supplied RAM, a 20-bit bus, registers, FLAGS, fetch, stack primitives, immediate register MOV, NOP, HLT, a flat loader, debugger and trace. Its historical independent audit is [here](audit-0.0.1.md). Tasks 8–12 added ModR/M decoding, effective addresses, register/memory MOV, immediate and accumulator/moffs MOV, segment MOV and trace byte capture. Task 13 adds an integration example and tests. The [instruction matrix](instruction-support.md) records 30 supported primary values and 226 entirely unsupported; this does not establish full compatibility.

## Components and interfaces

`Ram` and `MemoryBus` supply storage and translation. `Registers8086`, `Flags8086` and `Cpu8086` expose state, fetch, stack primitives, `step()` and bounded `run()`. `decode_modrm_8086`, `fetch_modrm_8086`, `calculate_effective_address_8086` and `decode_8086` expose decoding and addressing. Typed operands and `StepResult` carry operations and fetched bytes. The flat loader and CLI provide execution, trace and debugger commands. See [architecture](../ARCHITECTURE.md) for lifetimes and reset contracts.

## Verification and limitations

Existing suites enumerate 256 primary opcodes, 1024 combinations for 88–8B, 512 for C6/C7 and 512 for 8C/8E. Integration checks independently specified state, RAM, trace, debugger, limits and diagnostics. See [progress](../PROGRESS.md) for run-specific results. The loader does not wrap a file around RAM; CPU instruction fetch wraps IP, a separate property. Hardware prefetch, hardware exceptions, segment overrides, interrupts, BIOS, devices and timing are not modeled.

## Task 14 review priorities

- Determine exact original 8086/8088 word behavior at offset FFFF separately for data, stack and instruction fetch, and differences from modern x86. A generic segment-wrap reference is insufficient proof for all access types.
- Review stack and instruction-fetch overflow, physical wrap, DS/SS selection and special ModR/M forms.
- Review unsupported extensions, operand read/write order and segment-register loads, including historical interrupt behavior.
- Examine self-modification and the simplified direct-fetch model without a hardware prefetch queue.
- Check FLAGS preservation and trace bytes, lengths and operands, including wrapping and self-modification.
- Review CLI, debugger, loader boundaries, reset and restart, and independently verify test expectations against authoritative sources.
