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
running game keeps its original board-firmware path; these offline helpers
prepare native code for its installed images. The undumped MCU protocol model
is disclosed in the board manifest.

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

Source workflows may also point `--tools-dir` at an existing equivalent pinned
`psxrecomp-game` and `psxrecomp-bios` build. Use `--build-emitters` with the native
`--toolchain-bin` and `--jobs` to run the shared builder for both targets. It
records the pair's actual digests and source/profile fingerprint beside the
tools. Generation consumes that declared matching pair; later reuse keeps the
same identity checks. The tools do not need to be copied or renamed. Frozen
developer SDKs keep their bundled pair and BIOS fingerprint.

## Compiled Windows player packages

`tools/package_player.py` owns ZN-2 player staging and ZIP verification. Title
wrappers supply their root, executable name and runtime target. Configure the
normal runtime with `PSX_BUILD_MODE=release`, `PSX_RELEASE_CHANNEL=public` and
`PSX_SOURCE_COMMIT` set to the title's current commit, then build optimized
Release. Public players retain the shared rings/TCP-off default.

Pass `--root`, `--exe-name`, `--runtime-target`, `--build-dir`, `--stage`,
`--output`, `--channel public`, and `--objdump`. Declare the linked SDL3 and zlib
notices with `--dependency-notice PATH=SDL3-LICENSE.txt` and
`--dependency-notice PATH=zlib-LICENSE.txt`. The tool reuses shared PSX mod,
execution-contract and Windows-import staging checks. The board's original
BIOS/game/sound data is selected by the player and is never bundled.

Archives require clean default-branch title source and committed default-history
dependency pins. `--stage-only` prepares an unarchived candidate with those
merged dependencies. It does not create a release archive. Player packages
contain compiled code and need no build tools or first-run compilation.
