#!/usr/bin/env python3
"""Package a compiled ZN-2 Windows player with player-supplied board firmware."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tomllib
import zipfile

ENGINE = Path(__file__).resolve().parents[1]
FRAMEWORK = ENGINE / 'external/psxrecomp'


def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def git(path, *args):
    return subprocess.check_output(['git', '-C', str(path), *args], text=True).strip()


def cache_values(build):
    values = {}
    for line in (build / 'CMakeCache.txt').read_text(encoding='utf-8-sig').splitlines():
        if line and not line.startswith(('#', '//')) and '=' in line:
            key, value = line.split('=', 1)
            values[key.split(':', 1)[0]] = value
    return values


def source_identity(root, stage_only):
    paths = {'game': root, 'sonyzn2': ENGINE, 'psxrecomp': FRAMEWORK,
             'recomp_ui': root / 'recomp-ui'}
    heads = {name: git(path, 'rev-parse', 'HEAD') for name, path in paths.items()}
    for name, path in paths.items():
        if git(path, 'status', '--porcelain'):
            raise ValueError('Packaging requires a clean source tree: ' + str(path))
        if name != 'game' or not stage_only:
            subprocess.run(['git', '-C', str(path), 'merge-base', '--is-ancestor',
                            heads[name], 'refs/remotes/origin/master'], check=True)
    if not stage_only and git(root, 'branch', '--show-current') != 'master':
        raise ValueError('Archives are cut from the title default branch; use --stage-only for a candidate')
    if (git(root, 'rev-parse', 'HEAD:sonyzn2') != heads['sonyzn2'] or
            git(root, 'rev-parse', 'HEAD:recomp-ui') != heads['recomp_ui'] or
            git(ENGINE, 'rev-parse', 'HEAD:external/psxrecomp') != heads['psxrecomp']):
        raise ValueError('Working dependencies differ from their committed pins')
    return heads


def compiled_player(root, build, exe_name, channel, source):
    cache = cache_values(build)
    expected_roots = {'CMAKE_HOME_DIRECTORY': root, 'SONYZN2_ROOT': ENGINE,
                      'PSXRECOMP_ROOT': FRAMEWORK, 'RECOMP_UI_ROOT': root / 'recomp-ui',
                      'RECOMP_SHARED_CORE_ROOT': FRAMEWORK / 'external/shared-cores',
                      'RECOMP_NET_ROOT': FRAMEWORK / 'lib/recomp-net',
                      'RECOMP_RBENGINE_ROOT': FRAMEWORK / 'lib/retcomm-rbengine'}
    for name, expected in expected_roots.items():
        if not cache.get(name) or Path(cache[name]).resolve() != expected.resolve():
            raise ValueError('Build source does not match the pinned package source: ' + name)
    if cache.get('PSX_BUILD_MODE') != 'release' or cache.get('PSX_RELEASE_CHANNEL') != channel:
        raise ValueError('Use PSX_BUILD_MODE=release and the matching PSX_RELEASE_CHANNEL')
    if cache.get('PSX_SOURCE_COMMIT') != source['game']:
        raise ValueError('Reconfigure the build with PSX_SOURCE_COMMIT set to the current title HEAD')
    commands = json.loads((build / 'compile_commands.json').read_text(encoding='utf-8-sig'))
    main = next(row for row in commands if row['file'].replace('\\', '/').endswith('/runtime/src/main.cpp'))
    command = main.get('command', ' '.join(main.get('arguments', [])))
    if not re.search(r'(?:^|\s)(?:-O[23s]|/O[12x])(?:\s|$)', command) or not re.search(r'(?:-D|/D)NDEBUG(?:\s|$)', command):
        raise ValueError('The compiled player must use optimized Release flags')
    if 'profile-generate' in command or 'profile-instr-generate' in command:
        raise ValueError('An instrumented training build is not a player package')
    for name in ('PSX_HAS_DIAGNOSTIC_RINGS', 'PSX_HAS_TCP_DEBUG'):
        if channel == 'public' and not re.search(r'(?:-D|/D)' + name + r'=0(?:\s|$)', command):
            raise ValueError('Public ZN-2 players use the shared rings/TCP-off default: ' + name)
    execution = json.loads((build / (exe_name + '.execution.json')).read_text())
    if execution.get('profile') != 'ENHANCED':
        raise ValueError('ZN-2 players use the default ENHANCED execution profile')
    return execution


def main(default_root=None, default_exe=None, default_target=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=default_root, required=default_root is None)
    parser.add_argument('--exe-name', default=default_exe, required=default_exe is None)
    parser.add_argument('--runtime-target', default=default_target, required=default_target is None)
    parser.add_argument('--build-dir', type=Path, required=True)
    parser.add_argument('--stage', type=Path, required=True)
    parser.add_argument('--output', type=Path)
    parser.add_argument('--stage-only', action='store_true')
    parser.add_argument('--channel', choices=('public', 'playtest'), required=True)
    parser.add_argument('--objdump', required=True)
    parser.add_argument('--dependency-notice', action='append', default=[], metavar='PATH=NAME')
    args = parser.parse_args()
    root = args.root.resolve(); build = args.build_dir.resolve(); stage = args.stage.resolve()
    output = args.output.resolve() if args.output else None
    if not args.stage_only and output is None:
        parser.error('--output is required unless --stage-only is selected')
    if args.stage_only and output is not None:
        parser.error('--stage-only does not create an archive')
    if stage.exists() or (output and output.exists()):
        raise ValueError('Preserving existing staging/output; choose fresh task-owned paths')
    if not args.exe_name or Path(args.exe_name).name != args.exe_name:
        raise ValueError('--exe-name must be a filename stem')
    sys.path.insert(0, str(FRAMEWORK / 'tools'))
    import package_title_release as shared
    source = source_identity(root, args.stage_only)
    compiled_player(root, build, args.exe_name, args.channel, source)
    game = tomllib.loads((root / 'game.toml').read_text())
    title = game['game']['name']
    version = (build / 'psx_game_version.txt').read_text().strip()
    if (root / 'VERSION').is_file() and (root / 'VERSION').read_text().strip() != version:
        raise ValueError('Built game version differs from VERSION')
    exe = args.exe_name + '.exe'
    stage.mkdir(parents=True)
    for name in (exe, 'game.toml', 'board.toml', 'sonyzn2-board.json',
                 args.exe_name + '.execution.json', 'psx_game_version.txt'):
        shutil.copyfile(build / name, stage / name)
    shutil.copytree(build / 'assets', stage / 'assets')
    for argv in (
        ['stage-mods', '--build-path', str(build), '--stage', str(stage), '--runtime-target', args.runtime_target],
        ['stage-execution', '--binary', str(stage / exe), '--manifest',
         str(build / (args.exe_name + '.execution.json')), '--output', str(stage / 'EXECUTION_MANIFEST.json')]):
        subprocess.run([sys.executable, str(FRAMEWORK / 'tools/release_stage.py'), *argv], check=True)
    licenses = stage / 'licenses'; licenses.mkdir()
    for notice in (FRAMEWORK / 'runtime/licenses').iterdir():
        if notice.is_file():
            shutil.copyfile(notice, licenses / notice.name)
    for path, name in (
        (root / 'LICENSE', 'game-LICENSE'), (ENGINE / 'LICENSE', 'sonyzn2-LICENSE'),
        (ENGINE / 'THIRD_PARTY_NOTICES.md', 'sonyzn2-THIRD_PARTY_NOTICES.md'),
        (ENGINE / 'third_party/superzazu/LICENSE', 'z80-LICENSE'),
        (FRAMEWORK / 'LICENSE', 'psxrecomp-LICENSE'),
        (FRAMEWORK / 'PERMISSIONS.md', 'psxrecomp-PERMISSIONS.md'),
        (FRAMEWORK / 'THIRD_PARTY_ATTRIBUTION.md', 'psxrecomp-THIRD_PARTY_ATTRIBUTION.md'),
        (FRAMEWORK / 'lib/retcomm-rbengine/LICENSE', 'retcomm-rbengine-LICENSE'),
        (root / 'recomp-ui/LICENSE', 'recomp-ui-LICENSE'),
        (root / 'recomp-ui/src/third_party/imgui/LICENSE.txt', 'imgui-LICENSE.txt')):
        shutil.copyfile(path, licenses / name)
    for item in args.dependency_notice:
        path, separator, name = item.rpartition('=')
        if not separator or not name or Path(name).name != name:
            raise ValueError('--dependency-notice needs an existing PATH and simple NAME')
        shutil.copyfile(path, licenses / name)
    if not all((licenses / name).is_file() for name in ('SDL3-LICENSE.txt', 'zlib-LICENSE.txt')):
        raise ValueError('Provide the linked SDL3 and zlib notices with --dependency-notice PATH=NAME')
    for sub in ('fonts', 'img'):
        notice = root / 'recomp-ui/assets/common' / sub / 'NOTICE.md'
        if notice.is_file():
            shutil.copyfile(notice, stage / 'assets' / sub / 'NOTICE.md')
    (stage / 'START_HERE.txt').write_text(
        f'{title} — {version} — Windows player\n\n'
        f'Run {exe}. Select the original BIOS archive, game archive and any\n'
        'sound firmware requested by the launcher. It validates and prepares\n'
        'the data automatically, then enables Play. No build tools are needed.\n'
        'Use Controls for keyboard/controller assignment and Mods for optional\n'
        'features. Original files remain unchanged.\n\n'
        'Keep your saves and settings when updating. Native EEPROM is saved as\n'
        'eeprom.nv; save states belong to the build that created them.\n'
        'No original board ROM or BIOS data is included. The board disclosure\n'
        'and undumped-MCU protocol-model notes are in sonyzn2-board.json and\n'
        'licenses/sonyzn2-THIRD_PARTY_NOTICES.md.\n', encoding='utf-8', newline='\n')
    packages = shared.staged_mod_ids(stage)
    shared.check_public_mod_packages(stage, packages)
    if 'psx.integration.playable-replays' not in packages:
        raise ValueError('The visible Playable Replays mod is required')
    replay = tomllib.loads((stage/'mods/bundled/psx.integration.playable-replays/1.0.0/manifest.toml').read_text())
    if not next(feature for feature in replay['feature'] if feature['id'] == 'playable-replays')['default_enabled']:
        raise ValueError('Playable Replays must keep its default-on setting')
    # Fresh staging contains only the explicitly selected compiled payload.
    # Board inputs remain player-owned; do not add generic asset-absence hunts.
    for path in stage.rglob('*'):
        if path.is_symlink():
            raise ValueError('Unexpected package link: ' + str(path))
    imports = shared.windows_imports(stage / exe, args.objdump)
    manifest = dict(kind='candidate' if args.stage_only else 'player', version=version, channel=args.channel,
        binary_sha256=sha(stage / exe), source=source, execution_profile='ENHANCED',
        debug_tools=args.channel != 'public', diagnostic_rings=args.channel != 'public',
        setup_wizard=False, bundled_bios_data=False, packaging_tool_sha256=sha(Path(__file__)),
        mods=packages, windows_imports=imports,
        files={p.relative_to(stage).as_posix():sha(p) for p in sorted(stage.rglob('*')) if p.is_file()})
    (stage / 'PACKAGE_MANIFEST.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8', newline='\n')
    if args.stage_only:
        print(json.dumps(dict(stage=str(stage), binary_sha256=manifest['binary_sha256'], source=source)))
        return 0
    output.parent.mkdir(parents=True, exist_ok=True)
    temporary = output.with_suffix(output.suffix + '.partial')
    if temporary.exists():
        raise ValueError('Preserving existing partial archive')
    with zipfile.ZipFile(temporary, 'x', compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for path in sorted(stage.rglob('*')):
            if path.is_file():
                archive.write(path, args.exe_name + '/' + path.relative_to(stage).as_posix())
    with zipfile.ZipFile(temporary) as archive:
        if archive.testzip() is not None:
            raise ValueError('Archive integrity verification failed')
        for name, digest in manifest['files'].items():
            with archive.open(args.exe_name + '/' + name) as stream:
                actual = hashlib.file_digest(stream, 'sha256').hexdigest()
            if actual != digest:
                raise ValueError('Archive member differs: ' + name)
        if json.loads(archive.read(args.exe_name + '/PACKAGE_MANIFEST.json')) != manifest:
            raise ValueError('Archive provenance differs')
    temporary.replace(output)
    (Path(str(output) + '.sha256')).write_text(sha(output) + '  ' + output.name + '\n', encoding='ascii')
    print(json.dumps(dict(artifact=str(output), sha256=sha(output), binary_sha256=manifest['binary_sha256'],
                         source=source, version=version, files=len(manifest['files']) + 1)))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
