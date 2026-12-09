#!/usr/bin/env python3
"""Compile original ZN-2 ROM inputs into guarded native C, without a boot capture."""
import argparse
import base64
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import tomllib
import zipfile

from coh_decode import decode_kernel, decode_boot_driver
from rom_manifest import load_regions


def resources():
    return Path(getattr(sys, '_MEIPASS', Path(__file__).resolve().parents[1]))


def file_digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def source_commit(path):
    return subprocess.check_output(['git', '-C', str(path), 'rev-parse', 'HEAD'], text=True).strip()


def bios_fingerprint(framework, profile):
    return subprocess.check_output(['cmake', '-DROOT='+framework.as_posix(),
        '-DPROFILE='+profile.as_posix(), '-P', str(framework/'tools/bios_emitter_fingerprint.cmake')],
        text=True).strip()


def build_emitter_pair(framework, profile, tools, toolchain_bin, jobs):
    """Use the existing shared builder, then declare exactly the pair it built."""
    sys.path.insert(0, str(framework/'tools'))
    spec = importlib.util.spec_from_file_location('zn2_shared_emitter_builder', framework/'tools/package_title_release.py')
    shared = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = shared
    spec.loader.exec_module(shared)
    ctx = shared.Context()
    ctx.recompiler_build = tools
    ctx.work = tools.parent
    ctx.jobs = jobs
    ctx.tc = shared.Toolchain('windows' if os.name == 'nt' else 'linux', toolchain_bin)
    shared.build_emitters(ctx)  # Always builds BOTH native targets against this source.
    suffix = ctx.tc.exe_suffix
    pair = dict(schema=1, framework_commit=source_commit(framework),
                profile_sha256=file_digest(profile), bios_fingerprint=bios_fingerprint(framework, profile),
                game=dict(name='psxrecomp-game'+suffix, sha256=file_digest(tools/('psxrecomp-game'+suffix))),
                bios=dict(name='psxrecomp-bios'+suffix, sha256=file_digest(tools/('psxrecomp-bios'+suffix))))
    (tools/'sonyzn2-emitter-pair.json').write_text(json.dumps(pair, indent=2)+'\n', encoding='utf8')


def module_images(regions, recipe):
    kernel = decode_kernel(regions['bios'], regions['cat702_1'])
    if hashlib.sha256(kernel).hexdigest() != '30d9d9f0f4a20e7dd7687db381ecb734387a3de7e448290487e1965d6fa5235c':
        raise ValueError('Decoded COH kernel identity mismatch')
    # Original B0:63 (26C8) restores these executable spans from BFC06600
    # after the protected loader returns. Keep both native byte variants.
    restored = bytearray(kernel)
    source = 0x6600
    for low, high in ((0x16e4, 0x23e0), (0x27ac, 0x2f5c)):
        restored[low - 0x500:high - 0x500] = regions['bios'][source:source + high - low]
        source += high - low
    images = dict(kernel=kernel, exception=kernel[0xed4 - 0x500:0xee4 - 0x500],
                  kernel_restored=bytes(restored))
    for name, definition in recipe.get('images', {}).items():
        if name == 'driver':
            image, destination = decode_boot_driver(regions['bankedroms'], regions['cat702_1'], regions['cat702_2'])
            if destination != 0x801f0000:
                raise ValueError('Unexpected installed-driver destination')
            image = image[:definition['size']]
        else:
            start = definition['offset']
            image = bytes(regions[definition['region']][start:start + definition['size']])
        if len(image) != definition['size'] or hashlib.sha256(image).hexdigest() != definition['sha256']:
            raise ValueError('Original module identity mismatch: ' + name)
        images[name] = image
    if recipe.get('kernel_patches'):
        operations = []
        for patch in recipe['kernel_patches']:
            start, size = patch['address'] - 0x500, patch['size']
            if not 0 <= start < start + size <= len(restored):
                raise ValueError('Kernel patch lies outside the installed image')
            if any(start < end and previous < start + size for previous, end, _ in operations):
                raise ValueError('Conflicting kernel patch spans')
            if hashlib.sha256(restored[start:start + size]).hexdigest() != patch['before_sha256']:
                raise ValueError('Kernel patch expected-byte guard mismatch')
            if patch['op'] == 'zero':
                data = bytes(size)
            elif patch['op'] == 'copy':
                offset = patch['offset']
                data = images[patch['image']][offset:offset + size]
                if len(data) != size:
                    raise ValueError('Kernel patch source lies outside its original image')
            else:
                raise ValueError('Unsupported offline kernel operation')
            operations.append((start, start + size, data))
        for start, end, data in operations:
            restored[start:end] = data
        images['kernel_patched'] = bytes(restored)
    return images


def main(default_manifest=None, default_recipe=None):
    root = resources()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bios', type=Path, required=True, help='Original COH-3002C BIOS ZIP')
    parser.add_argument('--game', type=Path, help='Original arcade game ROM-set ZIP')
    parser.add_argument('--qsound', type=Path, help='Original dl-1425.bin or its ZIP')
    parser.add_argument('--manifest', type=Path, default=default_manifest or root/'bios/coh3002c_inputs.toml')
    parser.add_argument('--recipe', type=Path, default=default_recipe)
    parser.add_argument('--output', type=Path, help='Fresh private output directory')
    parser.add_argument('--tools-dir', type=Path, help='Directory containing the built native emitters')
    parser.add_argument('--framework-root', type=Path, help='PSXRecomp source root when running from source')
    parser.add_argument('--build-emitters', action='store_true', help='Build the current native pair through the shared builder before generation')
    parser.add_argument('--toolchain-bin', help='Native toolchain bin directory for --build-emitters')
    parser.add_argument('--jobs', type=int, default=4, help='Native emitter build parallelism')
    parser.add_argument('--verify-only', action='store_true', help='Validate originals and decoded module identities without output')
    parser.add_argument('--prepare-only', action='store_true', help='Prepare private module inputs without emitting C')
    args = parser.parse_args()
    try:
        selected = dict(bios=args.bios, game=args.game, qsound=args.qsound)
        manifest = tomllib.loads(args.manifest.read_text(encoding='utf8'))
        for source in {rom['source'] for rom in manifest['rom']}:
            if not selected.get(source):
                raise ValueError('Select the original --' + source + ' input')
        regions, report = load_regions(args.manifest, selected)
        recipe = json.loads(args.recipe.read_text(encoding='utf8')) if args.recipe else {}
        common = json.loads((root/'bios/coh3002c_modules.json').read_text(encoding='utf8'))
        images = module_images(regions, recipe)
        report['native_modules'] = {name: dict(size=len(image), sha256=hashlib.sha256(image).hexdigest())
                                    for name, image in images.items()}
        if args.verify_only:
            print(json.dumps(report, indent=2))
            return 0
        if not args.output:
            parser.error('--output is required unless --verify-only is used')
        output = args.output.resolve()
        if output.exists():
            raise ValueError('Preserving existing output; select a fresh private directory')
        framework = (args.framework_root or root/'external/psxrecomp').resolve()
        tools = (args.tools_dir or root/'libexec').resolve()
        profile = root/'bios/COH3002C.toml'
        frozen = getattr(sys, 'frozen', False)
        if args.build_emitters and (frozen or args.prepare_only or args.jobs < 1):
            raise ValueError('--build-emitters is a source-generation operation with positive --jobs')
        if not args.prepare_only and not frozen:
            if source_commit(framework) != source_commit(root/'external/psxrecomp'):
                raise ValueError('Emitter source differs from the pinned PSXRecomp commit')
            if args.build_emitters:
                build_emitter_pair(framework, profile, tools, args.toolchain_bin, args.jobs)
        suffix = '.exe' if os.name == 'nt' else ''
        # Sony builds rename the same pinned PSX emitters. A source workflow
        # may reuse that exact PSX build without copying/renaming its binaries.
        # Families are complete pairs; never combine independently found tools.
        pairs = [(tools/('sonyzn2-recompiler' + suffix), tools/('sonyzn2-bios' + suffix)),
                 (tools/('psxrecomp-game' + suffix), tools/('psxrecomp-bios' + suffix))]
        pair_receipt = None
        if not args.prepare_only and not frozen:
            receipt = tools/'sonyzn2-emitter-pair.json'
            if not receipt.is_file():
                raise ValueError('Source generation needs a current declared pair; run with --build-emitters')
            pair_receipt = json.loads(receipt.read_text(encoding='utf8'))
            selected_pair = next((pair for pair in pairs
                if (pair[0].name, pair[1].name) == (pair_receipt['game']['name'], pair_receipt['bios']['name'])), None)
        else:
            selected_pair = next((pair for pair in pairs if all(path.is_file() for path in pair)), None)
        if not args.prepare_only and selected_pair is None:
            raise ValueError('A complete native emitter pair is missing; build SONYZN2_BUILD_RECOMPILER or use the packaged tool')
        game_tool, bios_tool = selected_pair or pairs[0]
        if not args.prepare_only and not frozen:
            if (pair_receipt.get('schema') != 1 or
                    pair_receipt['framework_commit'] != source_commit(framework) or
                    pair_receipt['profile_sha256'] != file_digest(profile) or
                    pair_receipt['bios_fingerprint'] != bios_fingerprint(framework, profile) or
                    pair_receipt['game']['sha256'] != file_digest(game_tool) or
                    pair_receipt['bios']['sha256'] != file_digest(bios_tool)):
                raise ValueError('Native emitter pair differs from its declared current build; use --build-emitters')
            # Ask the shared canonical source list/hash implementation. A cached
            # emitter must match this source, not merely its own old header.
            sys.path.insert(0, str(framework/'tools'))
            import compile_overlays as overlay
            with tempfile.TemporaryDirectory(prefix='zn2-emitter-check-') as check_dir:
                check = Path(check_dir)
                header = check/'overlay_codegen_hash.h'
                script = check/'hash.cmake'
                script.write_text(
                    'set(PSXRECOMP_CODEGEN_HASH_ROOT [=[' + framework.as_posix() + ']=])\n'
                    'include([=[' + (framework/'runtime/codegen_hash_sources.cmake').as_posix() + ']=])\n'
                    'set(SRCS ${PSXRECOMP_CODEGEN_HASH_SRCS})\n'
                    'set(OUT [=[' + header.as_posix() + ']=])\n'
                    'include([=[' + (framework/'runtime/hash_codegen.cmake').as_posix() + ']=])\n',
                    encoding='utf8')
                subprocess.run(['cmake', '-P', str(script)], check=True)
                expected_hash = overlay._read_codegen_hash(str(header))
                if expected_hash is None:
                    raise ValueError('Shared emitter source fingerprint was not generated')
                overlay.verify_recompiler_matches_tag(str(game_tool), expected_hash)
        # Complete input validation precedes every filesystem write.
        output.mkdir(parents=True)
        for folder in ('inputs', 'bios', 'native'):
            (output/folder).mkdir()
        for name, image in regions.items():
            (output/'inputs'/(name+'.bin')).write_bytes(image)
        entries = common['modules'] + recipe.get('modules', []) + recipe.get('variants', [])
        captures = []
        for entry in entries:
            entry = dict(entry)
            image = images[entry.pop('image')]
            if len(image) != entry['size']:
                raise ValueError('Native recipe image span mismatch')
            captures.append(dict(entry, bytes_b64=base64.b64encode(image).decode('ascii')))
        captures_path = output/'native/captures.json'
        captures_path.write_text(json.dumps(captures, indent=2), encoding='utf8')
        (output/'generation.json').write_text(json.dumps(report, indent=2), encoding='utf8')
        if args.prepare_only:
            print('Verified private module inputs: ' + str(output))
            return 0
        subprocess.run([str(bios_tool), '--config', str(profile), '--rom',
                        str(output/'inputs/bios.bin'), '--out-dir', str(output/'bios')], cwd=root, check=True)
        stamp = root/'bios/COH3002C.emitter.sha'
        if not frozen:
            fingerprint = pair_receipt['bios_fingerprint']
        elif stamp.is_file():
            fingerprint = stamp.read_text(encoding='utf8').strip()
        else:
            raise ValueError('Packaged SDK lacks its declared BIOS emitter fingerprint')
        (output/'bios/COH3002C.emitter.sha').write_text(fingerprint+'\n', encoding='utf8')
        sys.path.insert(0, str(framework/'tools'))
        import compile_overlays as overlay
        native = output/'native'
        kernel = images['kernel']
        (native/'kernel-module.psx').write_bytes(overlay.make_psxexe(0x500, 0x598, kernel, guard_bytes=0))
        (native/'seeds.txt').write_text('0x00000598\n', encoding='utf8')
        config = native/'codegen.toml'
        config.write_text('[game]\nname = "COH-3002C native modules"\nid = "COH3002C"\n'
            'exe = "kernel-module.psx"\nload_address = "0x00000500"\nentry_pc = "0x00000598"\n'
            'text_size = "0x90B0"\nstack_base = "0xA000CD20"\n[recompiler]\nseeds = "seeds.txt"\n', encoding='utf8')
        sys.argv = ['compile_overlays', '--captures', str(captures_path), '--game-toml', str(config),
            '--bios-profile', str(profile), '--recompiler', str(game_tool), '--runtime-include',
            str(framework/'runtime/include'), '--out-dir', str(native), '--static', '--cps', '--jobs', '1']
        overlay.main()
        print('Native C generated: ' + str(output))
        return 0
    except (ValueError, OSError, KeyError, TypeError, zipfile.BadZipFile, subprocess.CalledProcessError) as error:
        print('Recompilation failed: ' + str(error), file=sys.stderr)
        return 1


if __name__ == '__main__':
    raise SystemExit(main())
