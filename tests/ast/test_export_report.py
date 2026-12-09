"""ROM-free negative controls for authenticated-export report validation."""
import csv
import hashlib
import io
import json
from pathlib import Path
import tempfile
import unittest

from run_export_gate import SOURCE_DIRS, TEST_FILES, git_hash, hash_tree
from verify_gate_report import COUNTS, REQUIRED_CASES, ROM_KEYS, verify_export


def sha(data):
    return hashlib.sha256(data).hexdigest()


class ExportReportTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        root = Path(self.temp.name)
        self.source, self.results = root / 'source', root / 'results'
        self.results.mkdir()
        self.manifest = root / 'independent.json'
        # Synthetic bytes and expected digests, deliberately not a real ROM run.
        hashes = {key: sha(key.encode()) for key in ROM_KEYS}
        controls = {name: name.encode() for name in ('us-native.raw', 'us-diff.raw')}
        controls.update({f'smoke-{w}-{f}.csv': f'{w}-{f}'.encode()
                         for w in range(1, 5) for f in ('cold', 'carry')})
        table = io.StringIO()
        writer = csv.DictWriter(table, fieldnames=['test', 'control_sha256'])
        writer.writeheader()
        for name, data in controls.items():
            writer.writerow(dict(test=name, control_sha256=sha(data)))
        files = {f'{d}/fixture.c': d.encode() for d in SOURCE_DIRS}
        files.update({'tests/ast/' + n: n.encode() for n in TEST_FILES})
        files['tests/ast/input-hashes.json'] = json.dumps(hashes).encode()
        files['tests/ast/ast81-regression.csv'] = table.getvalue().encode()
        for name, data in files.items():
            dest = self.source / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)
        blobs = {p: git_hash('blob', data) for p, data in files.items()}
        trees = {d: hash_tree({p[len(d)+1:]: h for p, h in blobs.items()
                              if p.startswith(d + '/')}, set()) for d in SOURCE_DIRS}
        manifest = dict(commit='1'*40, tree=hash_tree(blobs, set()),
                        source_trees=trees, files=blobs, executables=[])
        raw = json.dumps(manifest).encode()
        self.manifest.write_bytes(raw)
        (self.results / 'source-export-manifest.json').write_bytes(raw)
        self.report = dict(suite='full', status='PASS', mandatory_gate=True,
                           source_kind='verified-export', test_files_scope='mandatory-inputs',
                           source_head=manifest['commit'], source_commit_tree=manifest['tree'],
                           source_trees=trees, export_manifest_sha256=sha(raw),
                           source_files_sha256=sha('\n'.join(f'{p}:{sha(files[p])}' for p in sorted(files)
                                                           if not p.startswith('tests/')).encode()),
                           test_files_sha256={n: sha(files['tests/ast/' + n]) for n in TEST_FILES},
                           expected_rom_sha256=hashes, validated_rom_sha256=hashes.copy(),
                           counts=COUNTS.copy(), matching_instrumentation={'candidate': {}, 'legacy_probe': {}},
                           cases=[dict(test=n, status='EXECUTED', returncode=0) for n in sorted(REQUIRED_CASES)])
        with (self.results / 'ast83-regression.csv').open('w', newline='') as f:
            writer = csv.DictWriter(f, fieldnames=['test', 'control_sha256', 'candidate_sha256', 'result'])
            writer.writeheader()
            for name, data in controls.items():
                label = name if name.startswith('us-') else name.replace('smoke-', 'restored-w').removesuffix('.csv')
                (self.results / (label + '.stdout')).write_bytes(data)
                writer.writerow(dict(test=name, control_sha256=sha(data), candidate_sha256=sha(data), result='PASS'))
        self.save()

    def save(self):
        (self.results / 'verification-report.json').write_text(json.dumps(self.report))

    def verify(self):
        return verify_export(self.results, self.source, self.manifest, '1'*40)

    def test_valid_synthetic_report(self):
        self.assertEqual(self.verify(), '1'*40)

    def test_reject_running(self):
        self.report['status'] = 'RUNNING'; self.save()
        with self.assertRaisesRegex(ValueError, 'completed passing'):
            self.verify()

    def test_reject_missing_case(self):
        self.report['cases'].pop(); self.save()
        with self.assertRaisesRegex(ValueError, 'Missing, duplicate'):
            self.verify()

    def test_reject_wrong_rom(self):
        self.report['validated_rom_sha256']['us'] = '0'*64; self.save()
        with self.assertRaisesRegex(ValueError, 'incorrect validated ROM'):
            self.verify()

    def test_reject_changed_trace(self):
        (self.results / 'us-native.raw.stdout').write_bytes(b'wrong')
        with self.assertRaisesRegex(ValueError, 'Raw compatibility trace'):
            self.verify()

    def test_reject_changed_source(self):
        (self.source / 'src/fixture.c').write_bytes(b'wrong')
        with self.assertRaisesRegex(ValueError, 'Export blob differs'):
            self.verify()

    def test_reject_manifest_substitution(self):
        path = self.results / 'source-export-manifest.json'
        manifest = json.loads(path.read_bytes())
        manifest['commit'] = '2'*40
        raw = json.dumps(manifest).encode()
        path.write_bytes(raw)
        self.report['export_manifest_sha256'] = sha(raw); self.save()
        with self.assertRaisesRegex(ValueError, 'differs from supplied manifest'):
            self.verify()

    def test_reject_self_manifest(self):
        with self.assertRaisesRegex(ValueError, 'independently acquired manifest'):
            verify_export(self.results, self.source, self.results / 'source-export-manifest.json')

    def test_reject_wrong_candidate(self):
        with self.assertRaisesRegex(ValueError, 'requested candidate'):
            verify_export(self.results, self.source, self.manifest, '2'*40)


if __name__ == '__main__':
    unittest.main()
