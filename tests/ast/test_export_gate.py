"""ROM-free tests of source-export authentication and evidence binding."""
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

from run_export_gate import SOURCE_DIRS, TEST_FILES, copy_verified, git_hash, sha
from verify_gate_report import verify_export_manifest


class ExportGateTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        root = Path(self.tmp.name)
        self.repo, self.dst, self.tests, self.out = (root / d for d in ('repo', 'src', 'tests', 'results'))
        self.repo.mkdir(); self.out.mkdir()
        self.git('init', '-q'); self.git('config', 'user.name', 'Test'); self.git('config', 'user.email', 'test@example.invalid')
        for directory in SOURCE_DIRS:
            folder = self.repo / directory
            folder.mkdir()
            (folder / 'a').write_bytes(directory.encode())
        # Git tree ordering: a.c sorts before a/ (directory has virtual slash).
        (self.repo / 'src/a').unlink(); (self.repo / 'src/a').mkdir()
        (self.repo / 'src/a/x').write_text('nested')
        (self.repo / 'src/a.c').write_text('source')
        (self.repo / 'src/a.c').chmod(0o755)
        tests = self.repo / 'tests/ast'; tests.mkdir(parents=True)
        for name in TEST_FILES:
            (tests / name).write_text(name)
        (tests / 'optional.py').write_text('not needed')
        self.git('add', '.'); self.git('commit', '-qm', 'fixture')
        files, executable = {}, []
        for line in self.git('ls-tree', '-r', 'HEAD').decode().splitlines():
            meta, path = line.split('\t')
            mode, kind, oid = meta.split(); self.assertEqual(kind, 'blob')
            files[path] = oid
            if mode == '100755':
                executable.append(path)
        self.manifest = dict(commit=self.rev('HEAD'), tree=self.rev('HEAD^{tree}'),
                             source_trees={d: self.rev('HEAD:' + d) for d in SOURCE_DIRS},
                             files=files, executables=executable)

    def git(self, *args):
        return subprocess.check_output(['git', '-C', str(self.repo), *args])

    def rev(self, ref):
        return self.git('rev-parse', ref).decode().strip()

    def copy(self):
        report = {}
        copy_verified(self.repo, self.dst, self.tests, self.manifest, report)
        return report

    def check_manifest(self, report):
        raw = json.dumps(self.manifest).encode()
        (self.out / 'source-export-manifest.json').write_bytes(raw)
        report['export_manifest_sha256'] = sha(raw)
        verify_export_manifest(self.out, self.repo, self.manifest['commit'], report, TEST_FILES)

    def test_complete_export(self):
        (self.repo / 'tests/ast/optional.py').unlink()
        (self.repo / 'src/untracked.c').write_text('must not compile')
        report = self.copy()
        self.assertEqual(set(report['test_files_sha256']), set(TEST_FILES))
        self.assertFalse((self.dst / 'src/untracked.c').exists())
        self.assertFalse((self.tests / 'optional.py').exists())
        self.check_manifest(report)

    def test_missing_engine_entry(self):
        del self.manifest['files']['src/a.c']
        with self.assertRaisesRegex(ValueError, 'Source tree differs'):
            self.copy()

    def test_modified_engine_blob(self):
        (self.repo / 'src/a.c').write_text('wrong')
        with self.assertRaisesRegex(ValueError, 'Export blob differs'):
            self.copy()

    def test_missing_test_identity(self):
        del self.manifest['files']['tests/ast/compare_probe.c']
        with self.assertRaisesRegex(ValueError, 'Missing mandatory test blob'):
            self.copy()

    def test_missing_test_file(self):
        (self.repo / 'tests/ast/compare_probe.c').unlink()
        with self.assertRaisesRegex(ValueError, 'Missing/unsafe export file'):
            self.copy()

    def test_bad_mode(self):
        self.manifest['executables'] = []
        with self.assertRaisesRegex(ValueError, 'Source tree differs'):
            self.copy()

    def test_wrong_candidate_root_tree(self):
        report = self.copy()
        self.manifest['tree'] = 'a' * 40
        report['source_commit_tree'] = self.manifest['tree']
        with self.assertRaisesRegex(ValueError, 'Export commit/tree differs'):
            self.check_manifest(report)

    def test_wrong_mandatory_test_blob_in_manifest(self):
        report = self.copy()
        self.manifest['files']['tests/ast/compare_probe.c'] = git_hash('blob', b'different')
        with self.assertRaisesRegex(ValueError, 'Export blob identities differ'):
            self.check_manifest(report)


class PlayerOamParityTests(unittest.TestCase):
    def test_matching_boundary(self):
        from full_gate_cases import ROOM_PROPERTY_FIELDS, require_rows
        row = dict.fromkeys(ROOM_PROPERTY_FIELDS, '0')
        require_rows([row], 1, ROOM_PROPERTY_FIELDS, 'room/property')

    def test_old_scratch_allowance_rejected(self):
        from full_gate_cases import ROOM_PROPERTY_FIELDS, require_rows
        row = dict.fromkeys(ROOM_PROPERTY_FIELDS, '0')
        for value in ('1', '2', None):
            with self.subTest(value=value):
                bad = dict(row, player_oam_scratch=value)
                with self.assertRaisesRegex(AssertionError, 'player_oam_scratch'):
                    require_rows([row, bad], 2, ROOM_PROPERTY_FIELDS, 'room/property')


if __name__ == '__main__':
    unittest.main()
