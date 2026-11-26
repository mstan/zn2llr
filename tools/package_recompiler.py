#!/usr/bin/env python3
"""Freeze the shared ROM-to-C driver and exact native emitters into one EXE."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emitters-dir', type=Path, required=True)
    parser.add_argument('--work-dir', type=Path, required=True)
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--consumer', type=Path)
    parser.add_argument('--name', default='sonyzn2-recompiler')
    parser.add_argument('--cmake', default='cmake')
    args = parser.parse_args()
    if not re.fullmatch(r'[A-Za-z0-9_-]+', args.name):
        parser.error('Invalid executable name')
    framework = ROOT/'external/psxrecomp'
    work = args.work_dir.resolve()/args.name
    if work.exists() or (args.output_dir/(args.name+'.exe')).exists():
        raise SystemExit('Preserving existing output; choose fresh work/output directories')
    work.mkdir(parents=True)
    bundle = work/'bundle'
    bundle.mkdir()
    (bundle/'bios').mkdir()
    for name in ('COH3002C.toml', 'coh3002c_seeds.json', 'coh3002c_inputs.toml', 'coh3002c_modules.json'):
        shutil.copyfile(ROOT/'bios'/name, bundle/'bios'/name)
    # The BIOS profile resolver finds the owning project by its CMake root.
    # Keep the original profile/seed paths valid in the self-contained bundle.
    shutil.copyfile(ROOT/'CMakeLists.txt', bundle/'CMakeLists.txt')
    fingerprint = subprocess.check_output([args.cmake, '-DROOT='+framework.as_posix(),
        '-DPROFILE='+(ROOT/'bios/COH3002C.toml').as_posix(), '-P',
        str(framework/'tools/bios_emitter_fingerprint.cmake')], text=True).strip()
    (bundle/'bios/COH3002C.emitter.sha').write_text(fingerprint+'\n', encoding='utf8')
    tracked = subprocess.check_output(['git', 'ls-files', 'runtime/include'], cwd=framework, text=True).splitlines()
    for name in tracked:
        source = framework/name
        if not source.is_file():
            continue
        target = bundle/'external/psxrecomp'/name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)
    # This generated stamp belongs to the actual emitter build, not Git.
    # Reuse the shared guard so the frozen SDK cannot claim another emitter.
    sys.path.insert(0, str(framework/'tools'))
    import compile_overlays as overlay
    emitter = args.emitters_dir/'sonyzn2-recompiler.exe'
    stamp = overlay.codegen_hash_header(str(framework/'runtime/include'), str(emitter))
    if not stamp:
        raise SystemExit('Missing emitter-generated code identity header')
    sdk_include = bundle/'external/psxrecomp/runtime/include'
    shutil.copyfile(stamp, sdk_include/'overlay_codegen_hash.h')
    overlay.verify_recompiler_matches_tag(str(emitter), overlay.codegen_hash(str(sdk_include)))
    notices = bundle/'licenses'
    notices.mkdir()
    for source, name in ((ROOT/'LICENSE','sonyzn2-LICENSE'),
            (ROOT/'THIRD_PARTY_NOTICES.md','sonyzn2-NOTICES.md'),
            (framework/'LICENSE','psxrecomp-LICENSE'),
            (framework/'THIRD_PARTY_ATTRIBUTION.md','psxrecomp-NOTICES.md')):
        shutil.copyfile(source, notices/name)
    entry = ROOT/'tools/zn2_codegen.py'
    if args.consumer:
        consumer = args.consumer.resolve()
        entry = consumer/'tools/recompile.py'
        shutil.copyfile(consumer/'LICENSE', notices/'game-LICENSE')
        shutil.copyfile(consumer/'board.toml', bundle/'board.toml')
        shutil.copytree(consumer/'codegen', bundle/'codegen')
    env = os.environ.copy()
    env.update(TEMP=str(work/'tmp'), TMP=str(work/'tmp'), PYINSTALLER_CONFIG_DIR=str(work/'pyinstaller'))
    (work/'tmp').mkdir()
    argv = [sys.executable, '-m', 'PyInstaller', '--onefile', '--console', '--noupx',
        '--name', args.name, '--distpath', str(args.output_dir.resolve()),
        '--workpath', str(work/'build'), '--specpath', str(work),
        '--paths', str(ROOT/'tools'), '--paths', str(framework/'tools'),
        '--add-data', str(bundle)+os.pathsep+'.']
    binaries = [args.emitters_dir/'sonyzn2-recompiler.exe', args.emitters_dir/'sonyzn2-bios.exe']
    binaries.extend(Path('C:/msys64/mingw64/bin')/name for name in
        ('libgcc_s_seh-1.dll','libstdc++-6.dll','libwinpthread-1.dll'))
    for binary in binaries:
        if not binary.is_file():
            raise SystemExit('Missing native compiler dependency: '+str(binary))
        argv.extend(('--add-binary', str(binary.resolve())+os.pathsep+'libexec'))
    subprocess.run([*argv, str(entry)], cwd=ROOT, env=env, check=True)
    result = args.output_dir/(args.name+'.exe')
    print(json.dumps(dict(executable=str(result), bytes=result.stat().st_size,
        sha256=hashlib.sha256(result.read_bytes()).hexdigest()), indent=2))


if __name__ == '__main__':
    main()
