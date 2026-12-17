# NASM examples

From a source checkout, run `./scripts/build-examples.ps1` to assemble all six sources into `build/examples`. Use `-NasmPath` to select a NASM executable. With a current build, run the examples as follows.

~~~powershell
./build/release/xEmu.exe --run ./build/examples/hello8086.bin --trace
./build/release/xEmu.exe --run ./build/examples/registers8086.bin --trace
./build/release/xEmu.exe --run ./build/examples/memory8086.bin --trace
./build/release/xEmu.exe --run ./build/examples/immediate8086.bin --trace
./build/release/xEmu.exe --run ./build/examples/segments8086.bin --trace
./build/release/xEmu.exe --run ./build/examples/unsupported.bin --trace
~~~

The unsupported example intentionally stops with exit code 3. The others halt successfully. These are flat byte streams, not DOS programs.

`segments8086` loads DS, ES and SS, reads DS and CS into GPRs, and stores and reloads ES through memory. With the default entry at `1000:0000`, it halts after 18 instructions with `AX=4000 BX=0010 CX=1234 DX=ABCD SP=FFFE BP=0020 SI=2000 DI=1000`, `CS=1000 DS=2000 ES=3000 SS=4000` and `FLAGS=F002`.

Open it with `./build/release/xEmu.exe --debug ./build/examples/segments8086.bin`. Use `step 2` and `regs` to check the first DS load, then `run` and `regs` for the final state. The memory commands below show the three stored words. `restart` restores the original image and entry, clears the example's data writes and resets the session instruction count.

| Debugger command | Expected bytes |
| --- | --- |
| `mem 0x20010 2` | `34 12` |
| `mem 0x40020 2` | `CD AB` |
| `mem 0x20030 2` | `00 30` |

`memory8086` writes and reads byte and word operands. At HLT it leaves AX=ABAB, BX=2000, CX=DX=1234 and RAM at 02000h as `34 12 AB` after nine instructions.

`immediate8086` executes seven instructions, leaving AX=12AB and RAM at 02000h as `34 12 AB 00 AB 12 AB`. It demonstrates C6/C7 /0 and A0-A3.
