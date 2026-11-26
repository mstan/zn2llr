# PS1 board-extension baseline

## Frozen source and build

Upstream PSXRecomp: `f35e7da7094b1db70cb228eda879c9dce3623e4c`.
The isolated checkout uses the normal source with no runtime edits. A subsequent
setup-guide-only correction does not change the compiled/tested runtime inputs.
Toolchain: Windows, MinGW GCC/G++ 15.2.0, Ninja, Release, Python 3.12.5.

```sh
cmake -S external/psxrecomp/recompiler -B <baseline-build> -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DPSXRECOMP_ENABLE_CHD=OFF -DBUILD_TESTING=ON
cmake --build <baseline-build> --parallel 4
<baseline-build>/psxrecomp-game --help
ctest --test-dir <baseline-build> --output-on-failure --parallel 2 --timeout 0
```

The managed CPU-only build and compiler launch passed. There were 202 registered
CTest entries: 183 passed, 16 failed and 3 were disabled. This is a recorded
comparison baseline, not a fully passing compatibility claim. No ROM-backed
PS1 gameplay or current-build save/load has been qualified against a ZN-2
candidate yet.

## Known pre-existing failures

| Test | First reported failure |
| --- | --- |
| mod_function_replacement_codegen_test | fallback body remains after replacement |
| mod_immediate_codegen_test | expected instruction mismatch; three codegen assertions |
| bios_regen_compare | comparison helper failed |
| overlay_guard_word_analysis_bound | guard word appeared in analysed code |
| bundled_release_layout | four Project Studio/scaffold contract failures |
| gpu_frame | Python module import failed |
| reachable_discovery_codegen | resume-PC dispatch guard assertion |
| mod_owned_display_controls | source guard expects a removed declaration |
| launcher_pad_mode_wiring | source guard expects two readback sites; finds three |
| netplay_start_failure_wiring | source guard cannot locate old branch spelling |
| gl_internal_scale_guards | multiple source guard errors/assertions |
| native_wide_line_batching | source guard cannot locate old flush function |
| overlay_candidate_capacity | alias-parse ordering assertion |
| render_pass_guards | source guard cannot locate old MMIO barrier spelling |
| vk_command_buffer_batching | queue-submit source assertion |
| resume_sections_resync | O0 fixture exits 3 |

Keep these distinct from newly introduced failures. A source-guard mismatch
alone does not prove product correctness or a product regression. Inspect the
affected observer when a candidate touches that surface. Exact private logs,
commands and retained artifacts are referenced in the central issue.

The baseline tests stage tracked `overlay_toolchain/` files in place. Those
test-created changes were restored in the isolated checkout after capture;
the original working PSX checkout and owner data were not modified.

## Consumer cases selected for later comparison

| Surface | Existing consumer | Status |
| --- | --- | --- |
| Direct runtime helper, 2D | MegaManX4Recomp (`e13b654f9d4914186a4f1e7ccd2db36f123f70aa`) | Input available; candidate not run |
| Game-runtime wrapper, 3D/overlays | TombaRecomp (`05d82b96d31c2bab59256095cdfec82ccd328310`) | Input available; candidate not run |
| Additional known integration | ApeEscapeRecomp (`347942fd4cc2b46479ecea7aa3aa332d751252b0`) | Input available; expand only for a concrete risk |

Both `psxrecomp_add_runtime_target` and `psxrecomp_add_game_runtime` are defined
in `runtime/runtime.cmake`. Existing CMake/config calls, generated CPUState
offsets and dispatch/overlay interfaces remain the compatibility contract.
The PS1 default profile is unchanged; its selected HLE/LLE execution profile
must stay matched in comparisons. ZN-2 explicitly uses REFERENCE/LLE.

Focused candidate source checks pass for `aot_overlay_discovery`,
`raw_module_input`, `cli_retail_bios_profile` and
`spu_sample_scheduler_default`. The explicit raw mapped-code frontend accepts
board ROM modules while the retail PS-X EXE parser still rejects ROM load
addresses. These four checks do not replace the pending ROM-backed consumer
runtime and current-build save/load comparisons.
