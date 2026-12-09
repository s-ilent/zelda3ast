"""ROM-free preparation contract; real original inputs are tested privately."""
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import zipfile

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('prepare_desktop', ROOT / 'tools/ast/prepare_desktop.py')
prep = importlib.util.module_from_spec(spec)
spec.loader.exec_module(prep)


class PreparationTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.output = self.root / 'output'
        self.images = {'original_w2': b'original', 'supplement_w2': b'supplement', 'us': b'base'}
        self.roles = {role: (len(data), prep.digest(data)) for role, data in self.images.items()}

    def archive(self, members):
        path = self.root / 'corpus.zip'
        with zipfile.ZipFile(path, 'w') as archive:
            for name, data in members:
                archive.writestr(name, data)
        return path

    def test_archive_selection_ignores_names_and_wrong_revisions(self):
        archive = self.archive([('../never-extract', b'original'), ('original.bs', b'WRONG123'),
                                ('nested/data', b'supplement'), ('base', b'base')])
        self.assertEqual(prep.read_corpus(archive, self.roles), self.images)
        self.assertFalse((self.root.parent / 'never-extract').exists())

    def test_missing_and_duplicate(self):
        archive = self.archive([('orig', b'original'), ('base', b'base')])
        with self.assertRaisesRegex(ValueError, 'supplement_w2'):
            prep.read_corpus(archive, self.roles)
        archive = self.archive([('orig', b'original'), ('alias', b'original'),
                                ('base', b'base'), ('supp', b'supplement')])
        with self.assertRaisesRegex(ValueError, 'duplicate matching original_w2'):
            prep.read_corpus(archive, self.roles)

    def test_exact_size_and_hash(self):
        path = self.root / 'input'
        for data in (b'original', b'ORIGINAL', b'original\0', b'orig'):
            path.write_bytes(data)
            if data == b'original':
                self.assertEqual(prep.verified_file(path, *self.roles['original_w2'], 'original'), data)
            else:
                with self.assertRaisesRegex(ValueError, 'size or SHA-256 mismatch'):
                    prep.verified_file(path, *self.roles['original_w2'], 'original')

    def test_success_and_existing_output_preserved(self):
        prep.prepare(self.output, [2], self.images, b'asset pack')
        self.assertEqual(set(p.name for p in self.output.iterdir()),
                         {'original2.rom', 'supplement2.rom', 'zelda3_assets.dat', 'manifest.json'})
        manifest = json.loads((self.output / 'manifest.json').read_text())
        self.assertEqual(manifest['episodes'], [2])
        for entry in manifest['inputs'].values():
            self.assertEqual(prep.digest((self.output / entry['file']).read_bytes()), entry['sha256'])
        self.assertIn('supplemental data only', manifest['inputs']['supplement_w2']['provenance'])
        with self.assertRaisesRegex(ValueError, 'already exists'):
            prep.prepare(self.output, [2], self.images, b'changed')
        self.assertEqual((self.output / 'zelda3_assets.dat').read_bytes(), b'asset pack')
        self.assertFalse(list(self.root.glob('.ast-prepare-*')))

    def test_extraction_failure_leaves_no_output(self):
        def fail(rom, work):
            (work / 'intermediate').write_bytes(rom)
            raise ValueError('mock extraction failure')
        with patch.object(prep, 'extract_base_assets', side_effect=fail):
            with self.assertRaisesRegex(ValueError, 'mock extraction failure'):
                prep.prepare(self.output, [2], self.images)
        self.assertFalse(self.output.exists())
        self.assertFalse(list(self.root.glob('.ast-prepare-*')))

    def test_reject_source_checkout_and_missing_parent(self):
        with self.assertRaisesRegex(ValueError, 'outside the source checkout'):
            prep.prepare(ROOT / 'private-output-test', [2], self.images, b'assets')
        with self.assertRaisesRegex(ValueError, 'parent directory'):
            prep.prepare(self.root / 'missing' / 'output', [2], self.images, b'assets')

    def test_manifest_matches_native_authentication(self):
        hashes = json.loads(prep.MANIFEST.read_text())
        source = (ROOT / 'src/ast_rom.c').read_text()
        for week in range(1, 5):
            for kind in ('original', 'supplement'):
                self.assertIn(hashes[f'{kind}_w{week}'], source)
        self.assertIn(prep.ASSET_SHA256, source)
        self.assertIn(str(prep.ASSET_SIZE), (ROOT / 'src/ast_rom.h').read_text())


if __name__ == '__main__':
    unittest.main()
