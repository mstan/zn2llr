#!/usr/bin/env python3
"""Validate original ROM inputs and assemble board-wired regions.

No archive paths are extracted. Member hashes describe original dump bytes;
the optional swap16 transform describes ROM wiring, not an input patch.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import tomllib
import zipfile


def load_regions(manifest_path, inputs):
    manifest_path = Path(manifest_path)
    raw_manifest = manifest_path.read_bytes()
    manifest = tomllib.loads(raw_manifest.decode('utf-8'))
    region_defs = {}
    for region in manifest['region']:
        name = region['name']
        if not re.fullmatch(r'[a-z][a-z0-9_]*', name) or name in region_defs:
            raise ValueError('Invalid or duplicate region: ' + name)
        if region['size'] <= 0 or not 0 <= region.get('fill', 255) <= 255:
            raise ValueError('Invalid region geometry: ' + name)
        region_defs[name] = region
    validated, occupied, identities = [], {name: [] for name in region_defs}, []
    for rom in manifest['rom']:
        source = Path(inputs[rom['source']])
        size, start, name = rom['size'], rom.get('offset', 0), rom['region']
        if name not in region_defs or size <= 0 or start < 0 or start + size > region_defs[name]['size']:
            raise ValueError('ROM span outside its region: ' + rom['file'])
        if any(start < hi and lo < start + size for lo, hi in occupied[name]):
            raise ValueError('Overlapping ROM spans: ' + name)
        occupied[name].append((start, start + size))
        if source.suffix.lower() == '.zip':
            with zipfile.ZipFile(source) as archive:
                matches = [i for i in archive.infolist()
                           if not i.is_dir() and i.filename.replace('\\', '/').rsplit('/', 1)[-1] == rom['file']]
                if len(matches) != 1:
                    raise ValueError('Expected exactly one archive member: ' + rom['file'])
                if matches[0].file_size != size:
                    raise ValueError('Wrong member size: ' + rom['file'])
                with archive.open(matches[0]) as member:
                    data = member.read(size + 1)
        else:
            with source.open('rb') as image:
                data = image.read(size + 1)
        if len(data) != size or hashlib.sha1(data).hexdigest() != rom['sha1'].lower():
            raise ValueError('Input size/hash mismatch: ' + rom['file'])
        identities.append({'file': rom['file'], 'size': size, 'sha1': rom['sha1'].lower()})
        transform = rom.get('transform', 'none')
        if transform == 'swap16':
            if size % 2:
                raise ValueError('Odd swap16 input: ' + rom['file'])
            swapped = bytearray(size)
            swapped[0::2], swapped[1::2] = data[1::2], data[0::2]
            data = swapped
        elif transform != 'none':
            raise ValueError('Unsupported ROM transform: ' + transform)
        validated.append((name, start, data))
    # No destination is allocated or written before every input passes.
    regions = {name: bytearray([r.get('fill', 255)]) * r['size'] for name, r in region_defs.items()}
    for name, start, data in validated:
        regions[name][start:start + len(data)] = data
    identity = hashlib.sha256(raw_manifest).hexdigest()
    report = {'manifest_sha256': identity, 'set': manifest['board']['set'],
              'inputs': identities,
              'regions': {name: {'size': len(data), 'sha256': hashlib.sha256(data).hexdigest()}
                          for name, data in regions.items()}}
    return regions, report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--manifest', required=True, type=Path)
    parser.add_argument('--bios', required=True, type=Path)
    parser.add_argument('--game', required=True, type=Path)
    parser.add_argument('--qsound', required=True, type=Path)
    parser.add_argument('--output', type=Path, help='Private region cache; omit to verify without disk output')
    args = parser.parse_args()
    regions, report = load_regions(args.manifest, {'bios': args.bios, 'game': args.game, 'qsound': args.qsound})
    if args.output:
        # Manifest pins every original member and all transforms. A changed
        # input cannot overwrite a different cache identity or owner file.
        destination = args.output / report['manifest_sha256']
        destination.mkdir(parents=True, exist_ok=True)
        for name, data in regions.items():
            target = destination / (name + '.bin')
            if target.exists():
                if hashlib.sha256(target.read_bytes()).hexdigest() != report['regions'][name]['sha256']:
                    raise ValueError('Existing region cache is corrupt: ' + str(target))
            else:
                with target.open('xb') as image:
                    image.write(data)
        report['output'] = str(destination)
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
