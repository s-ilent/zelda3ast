import tempfile
import unittest
from pathlib import Path
from matching_control import instrument, prepare_legacy_probe, validate_trace


class MatchingControlTests(unittest.TestCase):
    def test_good_sequence(self):
        self.assertEqual(len(validate_trace(b'MATCH,1,1,008034,00,01,12345678\nMATCH,2,2,008034,00,01,87654321\n', 2)), 2)

    def test_skipped_callback(self):
        with self.assertRaises(ValueError):
            validate_trace(b'MATCH,1,0,008034,00,01,12345678\n', 1)

    def test_missing_frame(self):
        with self.assertRaises(ValueError):
            validate_trace(b'MATCH,1,1,008034,00,01,12345678\n', 2)

    def test_duplicate_frame(self):
        with self.assertRaises(ValueError):
            validate_trace(b'MATCH,1,1,008034,00,01,12345678\nMATCH,1,1,008034,00,01,12345678\n', 2)

    def test_malformed_row(self):
        with self.assertRaises(ValueError):
            validate_trace(b'MATCH,1,1,unknown,00,01,12345678\n', 1)

    def test_instrumentation_anchors_fail_closed(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root/'src').mkdir()
            (root/'src/zelda_cpu_infra.c').write_text('static bool g_fail;\n')
            with self.assertRaises(ValueError):
                instrument(root)
            self.assertEqual((root/'src/zelda_cpu_infra.c').read_text(), 'static bool g_fail;\n')

    def test_legacy_probe_missing_anchor_fails(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root/'compare_probe.c').write_text('int main(void) { return 0; }\n')
            with self.assertRaises(ValueError):
                prepare_legacy_probe(root, root/'out.c')
            self.assertFalse((root/'out.c').exists())


if __name__ == '__main__':
    unittest.main()
