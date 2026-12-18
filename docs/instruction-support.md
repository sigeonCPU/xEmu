# Instruction support — 0.0.2 Pre-Alpha (WIP)

The core supports forms of 30 primary opcodes; the other 226 stop diagnostically. This is not a percentage of 8086 compatibility. `cpu_execution` tests all 256 primary values; other suites enumerate the ModR/M combinations.

| Opcode | Instruction | Width | ModR/M and REG | Length, bytes |
| --- | --- | --- | --- | --- |
| 88 / 89 | MOV r/m, register | 8 / 16 | all MOD and REG | 2–4 |
| 8A / 8B | MOV register, r/m | 8 / 16 | all MOD and REG | 2–4 |
| 8C | MOV r/m, segment | 16 | all MOD; REG 0–3: ES, CS, SS, DS | 2–4 |
| 8E | MOV segment, r/m | 16 | all MOD; REG 0, 2, 3: ES, SS, DS | 2–4 |
| A0 / A1 | MOV accumulator, DS:moffs | 8 / 16 | none | 3 |
| A2 / A3 | MOV DS:moffs, accumulator | 8 / 16 | none | 3 |
| B0–B7 | MOV register, immediate | 8 | none | 2 |
| B8–BF | MOV register, immediate | 16 | none | 3 |
| C6 / C7 | MOV r/m, immediate | 8 / 16 | all MOD; REG /0 only | 3–5 / 4–6 |
| 90 / F4 | NOP / HLT | — | none | 1 |

All supported instructions preserve FLAGS. MOD 11 selects a register; memory modes use 8086 address forms, including direct addressing at MOD 00 R/M 110. BP-based forms use SS, other forms DS. Segment overrides, MOV to CS, undocumented segment aliases and other MOV forms are unsupported. Invalid extensions stop without a guest exception and restore IP.

The functional model translates both bytes of a segmented word with 16-bit offsets and masks each physical address to 20 bits. At 1000:FFFF the physical addresses are 1FFFFh and 10000h. Fetch reads RAM directly. Hardware prefetch, timing and interrupt recognition after segment loads are outside this model.

The diagnostic stops for C6/C7 with REG > 0, 8C/8E with REG > 3 and MOV to CS enforce the supported subset. Historical chips can execute these encodings. The stop does not signal a guest #UD. See the [hardware evidence and model boundaries](audit-0.0.2.md).
