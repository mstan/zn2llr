"""Input rejection and wiring fixtures, using synthetic bytes only."""
import hashlib
import importlib.util
from pathlib import Path
import tempfile
import unittest
import zipfile

spec = importlib.util.spec_from_file_location('rom_manifest', Path(__file__).parents[1] / 'tools/rom_manifest.py')
loader = importlib.util.module_from_spec(spec)
spec.loader.exec_module(loader)


class RomManifestTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix='zn2-rom-fixture-')
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.image = bytes([0x12, 0x34, 0x56, 0x78])
        self.archive = self.root / 'input.zip'
        with zipfile.ZipFile(self.archive, 'w') as z:
            z.writestr('nested/original.bin', self.image)
        self.before = self.archive.read_bytes()

    def manifest(self, *, size=4, offset=2, digest=None, transform='swap16'):
        path = self.root / 'board.toml'
        digest = digest or hashlib.sha1(self.image).hexdigest()
        path.write_text(f'''[board]
set = "synthetic"
[[region]]
name = "program"
size = 8
fill = 255
[[rom]]
source = "image"
file = "original.bin"
region = "program"
size = {size}
offset = {offset}
sha1 = "{digest}"
transform = "{transform}"
''', encoding='utf-8')
        return path

    def test_original_wiring_and_immutable_input(self):
        regions, report = loader.load_regions(self.manifest(), {'image': self.archive})
        self.assertEqual(regions['program'], bytes.fromhex('ffff34127856ffff'))
        self.assertEqual(self.archive.read_bytes(), self.before)
        self.assertEqual(report['inputs'][0]['sha1'], hashlib.sha1(self.image).hexdigest())

    def test_bad_digest_and_size_rejected(self):
        for options in ({'digest': '0' * 40}, {'size': 3}):
            with self.subTest(options=options), self.assertRaises(ValueError):
                loader.load_regions(self.manifest(**options), {'image': self.archive})

    def test_duplicate_member_rejected(self):
        with zipfile.ZipFile(self.archive, 'a') as z:
            z.writestr('another/original.bin', self.image)
        with self.assertRaisesRegex(ValueError, 'exactly one archive member'):
            loader.load_regions(self.manifest(), {'image': self.archive})

    def test_region_overflow_rejected(self):
        with self.assertRaisesRegex(ValueError, 'outside its region'):
            loader.load_regions(self.manifest(offset=6), {'image': self.archive})

    def test_original_raw_firmware_input(self):
        raw = self.root / 'caller-selected.bin'
        raw.write_bytes(self.image)
        regions, _ = loader.load_regions(self.manifest(transform='none'), {'image': raw})
        self.assertEqual(regions['program'][2:6], self.image)
        self.assertEqual(raw.read_bytes(), self.image)


if __name__ == '__main__':
    unittest.main()
