# NASM examples

From a source checkout, run `./scripts/build-examples.ps1` to assemble all five sources into `build/examples`. Use `-NasmPath` to select a NASM executable. With a current build, run:

~~~powershell
./build/release/xEmu.exe --run ./build/examples/hello8086.bin --trace
./build/release/xEmu.exe --run ./build/examples/registers8086.bin --trace
./build/release/xEmu.exe --run ./build/examples/memory8086.bin --trace
./build/release/xEmu.exe --run ./build/examples/immediate8086.bin --trace
./build/release/xEmu.exe --run ./build/examples/unsupported.bin --trace
~~~

The unsupported example intentionally stops with exit code 3. The others halt successfully. These are flat byte streams, not DOS programs.

`memory8086` writes and reads byte and word operands. At HLT it leaves AX=ABAB, BX=2000, CX=DX=1234 and RAM at 02000h as `34 12 AB` after nine instructions.

`immediate8086` executes seven instructions, leaving AX=12AB and RAM at 02000h as `34 12 AB 00 AB 12 AB`. It demonstrates C6/C7 /0 and A0-A3.
