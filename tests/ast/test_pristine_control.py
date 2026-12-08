"""ROM-free tests for the pristine trace comparator (python3 -m unittest discover)."""
import unittest
from pristine_control import first_trace_difference


class TraceDifferenceTests(unittest.TestCase):
    def test_identical(self):
        self.assertIsNone(first_trace_difference(b'0,abc\n1,def\n', b'0,abc\n1,def\n'))

    def test_first_difference(self):
        result = first_trace_difference(b'0,abc\n1,bad\n2,bad\n', b'0,abc\n1,def\n2,ghi\n')
        self.assertEqual(result, dict(line=2, candidate=repr(b'1,bad\n'), upstream=repr(b'1,def\n')))

    def test_missing_or_extra_row(self):
        self.assertEqual(first_trace_difference(b'0\n', b'0\n1\n'),
                         dict(line=2, candidate='None', upstream=repr(b'1\n')))
        self.assertEqual(first_trace_difference(b'0\n1\n', b'0\n'),
                         dict(line=2, candidate=repr(b'1\n'), upstream='None'))

    def test_diagnostic_and_line_ending(self):
        self.assertEqual(first_trace_difference(b'warning\n0\n', b'0\n')['line'], 1)
        self.assertEqual(first_trace_difference(b'0\r\n', b'0\n')['line'], 1)


if __name__ == '__main__':
    unittest.main()
