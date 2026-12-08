import csv
import hashlib
import tempfile
import unittest
import zipfile
from pathlib import Path
from data_audit import AUDITS, Output, csv_fingerprint, member, snapshot_corpus, validate_output


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


class DataAuditTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)

    def archive(self, name, entries):
        path = self.root / name
        with zipfile.ZipFile(path, 'w') as z:
            for key, data in entries:
                z.writestr(key, data)
        return path

    def test_registry_unique_complete(self):
        self.assertEqual(len(AUDITS), 11)
        self.assertEqual(len({a.name for a in AUDITS}), 11)
        outputs = [o for a in AUDITS for o in a.outputs]
        self.assertEqual(len({o.name for o in outputs}), 13)
        self.assertEqual(sum(o.rows for o in outputs), 1000)
        self.assertTrue(all(len(bytes.fromhex(o.sha256)) == 32 for o in outputs))
        self.assertEqual({a.mode for a in AUDITS}, {'file', 'directory', 'stdout'})
        self.assertTrue(all(len(a.outputs) == 1 for a in AUDITS if a.mode != 'directory'))

    def test_rom_hash_failure(self):
        with zipfile.ZipFile(self.archive('input.zip', [('test.bs', b'bad')])) as z:
            with self.assertRaisesRegex(ValueError, 'SHA-256 mismatch'):
                member(z, lambda n: n.endswith('.bs'), 'original', sha(b'good'))

    def test_ambiguous_member(self):
        with zipfile.ZipFile(self.archive('input.zip', [('test.bs', b'good'), ('another.bs', b'good')])) as z:
            with self.assertRaisesRegex(ValueError, 'exactly one archive member, got 2'):
                member(z, lambda n: n.endswith('.bs'), 'original', sha(b'good'))

    def test_missing_member(self):
        with zipfile.ZipFile(self.archive('input.zip', [('test.txt', b'good')])) as z:
            with self.assertRaisesRegex(ValueError, 'exactly one archive member, got 0'):
                member(z, lambda n: n.endswith('.bs'), 'original', sha(b'good'))

    def test_restored_header_preserved_but_hash_stripped(self):
        body = b'\x01' * 32768
        raw = b'\x00' * 512 + body
        with zipfile.ZipFile(self.archive('input.zip', [('test.smc', raw)])) as z:
            self.assertEqual(member(z, lambda n: True, 'restored', sha(body), strip_header=True), ('test.smc', raw, sha(body)))
            with self.assertRaisesRegex(ValueError, 'SHA-256 mismatch'):
                member(z, lambda n: True, 'original', sha(body))

    def test_corpus_snapshot_only_validated_members(self):
        body = b'\x02' * 32768
        raw = b'\x00' * 512 + body
        entries = [('US (U).smc', body), ('other.txt', b'not needed')]
        hashes = {'us': sha(body)}
        for week in range(1, 5):
            entries.append((f'Dai-{week}-wa.bs', body))
            hashes[f'original_w{week}'] = sha(body)
            hashes[f'restored_w{week}'] = sha(body)
            self.archive(f'ast{week}.zip', [('restored.smc', raw), ('readme.txt', b'ignored')])
        self.archive('AST-PC-Corpus.zip', entries)
        target = self.root / 'snapshot'
        validated = {}
        snapshot_corpus(self.root, target, hashes, validated)
        self.assertEqual(validated, hashes)
        with zipfile.ZipFile(target / 'AST-PC-Corpus.zip') as z:
            self.assertEqual(len(z.namelist()), 5)
            self.assertNotIn('other.txt', z.namelist())
        with zipfile.ZipFile(target / 'ast1.zip') as z:
            self.assertEqual(z.namelist(), ['restored.smc'])
            self.assertEqual(z.read('restored.smc'), raw)

    def test_csv_line_endings_canonicalized(self):
        a = self.root / 'a.csv'
        b = self.root / 'b.csv'
        a.write_bytes(b'a,b\r\n1,2\r\n')
        b.write_bytes(b'a,b\n1,2\n')
        self.assertEqual(csv_fingerprint(a), csv_fingerprint(b))

    def test_same_count_altered_value_rejected(self):
        path = self.root / 'rows.csv'
        path.write_text('a,b\n1,2\n3,4\n')
        count, digest = csv_fingerprint(path)
        contract = Output(path.name, count, digest)
        validate_output(path, contract)
        path.write_text('a,b\n1,9\n3,4\n')
        with self.assertRaisesRegex(ValueError, 'differs from AST83 control'):
            validate_output(path, contract)
        path.write_text('a,b\n3,4\n1,2\n')
        with self.assertRaisesRegex(ValueError, 'differs from AST83 control'):
            validate_output(path, contract)
        path.write_text('a,b\n1,2\n')
        with self.assertRaisesRegex(ValueError, 'expected 2 rows, got 1'):
            validate_output(path, contract)

    def test_invalid_csv_rejected(self):
        path = self.root / 'rows.csv'
        for content in ('', 'a,a\n1,2\n', 'a,\n1,2\n', 'a,b\n1\n'):
            path.write_text(content)
            with self.subTest(content=content), self.assertRaises(ValueError):
                csv_fingerprint(path)


if __name__ == '__main__':
    unittest.main()
