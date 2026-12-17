# NASM examples

The release ZIP includes assembled binaries alongside their NASM sources. From the extracted release directory, run:

~~~powershell
./xEmu.exe --run ./examples/hello8086.bin --trace
./xEmu.exe --run ./examples/registers8086.bin --trace
./xEmu.exe --run ./examples/memory8086.bin --trace
./xEmu.exe --run ./examples/unsupported.bin --trace
~~~

The unsupported example intentionally stops with exit code 3. The others halt successfully. These are flat byte streams, not DOS programs.

From a source checkout, run `./scripts/build-examples.ps1` to assemble the sources into `build/examples`. Use `-NasmPath` to select a NASM executable.

`memory8086` writes and reads byte and word operands. At HLT it leaves AX=ABAB, BX=2000, CX=DX=1234 and RAM at 02000h as `34 12 AB` after nine instructions.
