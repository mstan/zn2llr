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
comparison baseline, not a fully passing compatibility claim. This initial
compiler-only record predates the built consumer comparison below.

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
| Direct runtime helper, 2D | MegaManX4Recomp (`e13b654f9d4914186a4f1e7ccd2db36f123f70aa`) | Matched HLE startup/scene and save/load pass; see route qualifications below |
| Game-runtime wrapper, 3D/overlays | TombaRecomp (`05d82b96d31c2bab59256095cdfec82ccd328310`) | Matched HLE startup/scene and save/load pass; see route qualifications below |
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

## Built consumer comparison

The frozen game sources and existing helper calls now build against both the
baseline and candidate. Both X4 and Tomba complete the same finite 4,000-frame
original-disc workload and successful current-build save/load. X4 reaches its
opening scene; Tomba reaches its opening village dialogue with 3D models.
All thirteen X4 captures match exactly. Tomba captures match through frame
3,300; later captures differ after snapshots requested at different frames,
including the dialogue cursor and moving sprites. These are representative
startup/game-scene checks, not a new full-game acceptance campaign.

The matched route uses `ENHANCED`, `PSX_BIOS_HLE=1` and the established BIOS HLE
path with `PSX_NATIVE_KERNEL=OFF`. The strict native-kernel baseline and
candidate both lack X4's `B0:12` service. The baseline also needed the already
landed shared-event-helper link repair from `e3620c9` to link this older HLE
route. That two-line conditional repair is retained with the baseline evidence;
it is not an unchanged-default-kernel qualification.

The consumer's old recomp-ui pin does not compile against the untouched
upstream baseline. Both matched builds therefore use the same compatible,
unchanged recomp-ui revision `9f2a449a9c9e1cffab51271d779763f71305de5a` through
the existing override. Compatibility with the frozen old UI is not claimed.
The game sources, helper calls and original input images remain unchanged.

Same-host elapsed samples were 13.72/13.36 seconds for X4 and 19.42/15.86
seconds for Tomba (baseline/candidate). Other managed jobs were active. The
samples show no observed slowdown on these routes; they do not establish a
quiet-host performance improvement. Per-run identities, operations and captures
remain in the private issue evidence.
