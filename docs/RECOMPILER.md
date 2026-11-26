# Developer recompiler

`sonyzn2-recompiler.exe` takes the original COH-3002C BIOS ZIP and generates
native BIOS C and guarded installed-kernel modules. No Python installation,
manual ROM extraction or private boot capture is needed with the packaged tool.

```text
sonyzn2-recompiler.exe --bios coh3002c.zip --output generated
```

`--verify-only` validates the originals and decoded module identities without
creating output. Outputs must use a fresh private directory. Input archives
remain unchanged. Generated guest C and decoded images stay outside Git.

The game consumer owns its ROM-set manifest, code addresses, image spans and
hashes. Its `TGMRecompiler.exe` adds those to the same engine pipeline. The
running game continues to execute the original BIOS decoder; these offline
helpers prepare native code for its installed images and do not change runtime
LLE selection. The undumped MCU and separate timing qualifications still apply.

Build the native emitters from this repository:

```sh
cmake -S . -B build-tools -DSONYZN2_BUILD_RECOMPILER=ON -DBUILD_TESTING=OFF
cmake --build build-tools --target psxrecomp-game psxrecomp-bios
```

For source-driven use, run `python tools/zn2_codegen.py` with the same input
arguments plus `--tools-dir build-tools/recompiler`. CMake must be on PATH.
To create the Windows executable, install PyInstaller 6.17.0 and invoke
`tools/package_recompiler.py --emitters-dir build-tools/recompiler
--work-dir <private-work> --output-dir dist`. The tool packages the pinned
emitters, required libraries, runtime headers, firmware profile and notices.

The ROM-to-C step does not invoke a host C compiler for the game. Compile its
generated C through the consumer's normal CMake target afterwards.
