import csv
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

from verify_gate_report import COUNTS, REQUIRED_CASES, ROM_KEYS, committed_inputs, sha, verify


class GateEvidenceTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        root = Path(self.tmp.name)
        self.repo = root / 'repo'
        self.out = root / 'results'
        self.repo.mkdir()
        self.out.mkdir()
        self.git('init', '-q')
        self.git('config', 'user.name', 'Test')
        self.git('config', 'user.email', 'test@example.invalid')
        tests = self.repo / 'tests/ast'
        tests.mkdir(parents=True)
        (self.repo / 'src').mkdir()
        (self.repo / 'src/engine.c').write_text('engine')
        (tests / 'runner.py').write_text('runner')
        self.roms = {key: sha(key.encode()) for key in ROM_KEYS}
        (tests / 'input-hashes.json').write_text(json.dumps(self.roms))
        names = ['us-native.raw', 'us-diff.raw'] + [f'smoke-{w}-{f}.csv' for w in range(1, 5) for f in ('cold', 'carry')]
        rows = []
        for name in names:
            digest = sha(name.encode())
            rows.append(dict(test=name, candidate_sha256=digest, control_sha256=digest, result='PASS'))
            label = name if name.startswith('us-') else name.replace('smoke-', 'restored-w').removesuffix('.csv')
            (self.out / (label + '.stdout')).write_bytes(name.encode())
        for path in (tests / 'ast81-regression.csv', self.out / 'ast83-regression.csv'):
            with path.open('w', newline='') as file:
                writer = csv.DictWriter(file, fieldnames=list(rows[0]))
                writer.writeheader()
                writer.writerows(rows)
        self.git('add', '.')
        self.git('commit', '-qm', 'candidate')
        commit, fingerprint, test_hashes, _ = committed_inputs(self.repo, 'HEAD')
        self.report = dict(suite='full', mandatory_gate=True, status='PASS', source_head=commit,
                           source_files_sha256=fingerprint, test_files_sha256=test_hashes,
                           expected_rom_sha256=self.roms, validated_rom_sha256=self.roms.copy(),
                           counts=COUNTS.copy(), matching_instrumentation={'candidate': {}, 'legacy_probe': {}},
                           cases=[dict(test=label, status='EXECUTED', returncode=0) for label in sorted(REQUIRED_CASES)])
        self.save()

    def git(self, *args):
        subprocess.run(['git', '-C', str(self.repo), *args], check=True, capture_output=True)

    def save(self):
        (self.out / 'verification-report.json').write_text(json.dumps(self.report))

    def reject(self, message):
        self.save()
        with self.assertRaisesRegex(ValueError, message):
            verify(self.out, self.repo)

    def test_valid_and_dirty_checkout(self):
        (self.repo / 'src/engine.c').write_text('dirty')
        self.assertEqual(verify(self.out, self.repo), self.report['source_head'])

    def test_stale_commit(self):
        self.git('commit', '--allow-empty', '-qm', 'new candidate')
        self.reject('HEAD differs')

    def test_source_fingerprint(self):
        self.report['source_files_sha256'] = 'bad'
        self.reject('Source fingerprint')

    def test_test_fingerprint(self):
        self.report['test_files_sha256']['runner.py'] = 'bad'
        self.reject('Test fingerprints')

    def test_focused_report(self):
        self.report['suite'] = 'base'
        self.reject('mandatory full gate')

    def test_interrupted_report(self):
        self.report['status'] = 'RUNNING'
        self.reject('mandatory full gate')

    def test_missing_case(self):
        self.report['cases'].pop()
        self.reject('probe executions')

    def test_duplicate_case(self):
        self.report['cases'].append(self.report['cases'][0])
        self.reject('probe executions')

    def test_failed_case(self):
        self.report['cases'][0]['returncode'] = 1
        self.reject('did not complete')

    def test_missing_rom(self):
        self.report['validated_rom_sha256'].pop('original_w4')
        self.reject('validated ROM')

    def test_lower_coverage(self):
        self.report['counts']['room_frames'] -= 1
        self.reject('coverage counts')

    def test_missing_matching(self):
        self.report['matching_instrumentation'] = {}
        self.reject('matching instrumentation')

    def test_trace_corruption(self):
        (self.out / 'us-diff.raw.stdout').write_bytes(b'corrupted')
        self.reject('Raw compatibility trace hash')


if __name__ == '__main__':
    unittest.main()
