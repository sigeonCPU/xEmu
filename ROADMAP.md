# Roadmap

- Tasks 0–4 — Environment, foundation, memory, CPU core and instruction execution: complete.
- Task 5 — Binary Loader & Debugger: complete, including Task 5.1 validation.
- Task 6 — Independent Core & Release Audit: complete. See the [audit](docs/audit-0.0.1.md).
- Task 7 — First Public Release: `v0.0.1-pre-alpha` published on GitHub.

## 0.0.2 Pre-Alpha — ModR/M & Memory Operands

- Task 8 — ModR/M Decoder: complete. The standalone decoder provides infrastructure for later instructions.
- Task 9 — Effective Address Calculation: complete. The component resolves logical and physical addresses with default DS/SS selection.
- Task 10 — MOV Register & Memory: complete. Opcodes 88-8B transfer byte and word register and RAM operands.
- Task 11 — MOV Immediate & Direct Address: complete. A0-A3 and C6/C7 /0 are supported.
- Task 12 — MOV Segment Registers: complete. Opcodes 8C and 8E complete the planned 0.0.2 instruction forms across 30 primary opcodes.
- Task 13 — Integration & NASM Examples: complete.
- Task 14 — [Independent technical and hardware audit](docs/audit-0.0.2.md) complete.
- Task 15 — Release 0.0.2: final version and release packaging.

At the Interrupts & I/O Bus milestone, investigate and implement 8086/8088 interrupt recognition delays after segment loads, accounting for CPU revision differences. Virtual devices, BIOS, guest OS boot and a graphical frontend remain future work.

The [audit preparation](docs/audit-preparation-0.0.2.md) records the questions raised before Task 14.
