"""ROM-free controls for recorded evidence replay."""
from pathlib import Path
import subprocess
import tempfile
import unittest

from replay_gate_evidence import RecordedCapture, compare_aggregates


class ReplayCaptureTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.path = Path(self.temp.name)
        self.cases = [{'test': 'one'}, {'test': 'two'}]
        (self.path / 'one.stdout').write_bytes(b'a,b\n1,2\n')
        (self.path / 'one.stderr').write_bytes(b'')
        (self.path / 'two.stdout').write_bytes(b'bytes\n')

    def test_text_bytes_and_combined_stderr(self):
        capture = RecordedCapture(self.path, self.cases)
        first = capture('one', [], text=True)
        self.assertEqual((first.stdout, first.stderr), ('a,b\n1,2\n', ''))
        second = capture('two', [], stderr=subprocess.STDOUT)
        self.assertEqual((second.stdout, second.stderr), (b'bytes\n', None))
        capture.finish()

    def test_out_of_order(self):
        with self.assertRaisesRegex(ValueError, 'order differs'):
            RecordedCapture(self.path, self.cases)('two', [])

    def test_missing_stderr(self):
        (self.path / 'one.stderr').unlink()
        with self.assertRaisesRegex(ValueError, 'Missing/unsafe capture'):
            RecordedCapture(self.path, self.cases)('one', [])

    def test_unconsumed(self):
        with self.assertRaisesRegex(ValueError, 'Unconsumed'):
            RecordedCapture(self.path, self.cases).finish()

    def test_unsafe_label(self):
        with self.assertRaisesRegex(ValueError, 'Invalid probe label'):
            RecordedCapture(self.path, [{'test': '../escape'}])('../escape', [])

    def test_symlink(self):
        (self.path / 'one.stderr').unlink()
        (self.path / 'one.stderr').symlink_to(self.path / 'two.stdout')
        with self.assertRaisesRegex(ValueError, 'Missing/unsafe capture'):
            RecordedCapture(self.path, self.cases)('one', [])

    def test_aggregate_exact_bytes(self):
        output = self.path / 'output'; output.mkdir()
        (self.path / 'aggregate.csv').write_bytes(b'a\r\n1\r\n')
        (output / 'aggregate.csv').write_bytes(b'a\r\n1\r\n')
        self.assertEqual(compare_aggregates(self.path, output), 1)
        (output / 'aggregate.csv').write_bytes(b'a\n1\n')
        with self.assertRaisesRegex(ValueError, 'CSV differs'):
            compare_aggregates(self.path, output)
        (output / 'aggregate.csv').unlink()
        with self.assertRaisesRegex(ValueError, 'CSV set differs'):
            compare_aggregates(self.path, output)


if __name__ == '__main__':
    unittest.main()
