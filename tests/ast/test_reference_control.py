"""ROM-free tests for the reference-only comparison contract."""
import unittest
from reference_control import compare, records, STEPS, TRACE_FIELDS


def trace(n=STEPS, wait=144):
    return (','.join(TRACE_FIELDS) + '\n' + ''.join(
        f'{i},0000,{"808088" if i >= n-wait else "808000"},00,00' + ',0'*(len(TRACE_FIELDS)-5) + '\n' for i in range(n))).encode()


class ReferenceTests(unittest.TestCase):
    def test_exact_control(self):
        a=trace(); r=compare(a,a,'test',restored=True)
        self.assertEqual(r['wait_boundary'],144)
        self.assertEqual(r['other_boundary'],456)

    def test_trace_divergence(self):
        with self.assertRaisesRegex(AssertionError,'first trace divergence'):
            compare(trace(),trace(wait=145),'test')

    def test_truncated_trace(self):
        with self.assertRaisesRegex(AssertionError,'row count'):
            records(trace(n=599))

    def test_step_sequence(self):
        with self.assertRaisesRegex(AssertionError,'step sequence'):
            records(trace().replace(b'15,0000,',b'14,0000,',1))

    def test_wrong_boundary_count(self):
        a=trace(wait=143)
        with self.assertRaisesRegex(AssertionError,'reference boundary'):
            compare(a,a,'test',restored=True)

    def test_wrong_final_boundary(self):
        a=trace().replace(b'599,0000,808088',b'599,0000,808000')
        with self.assertRaisesRegex(AssertionError,'reference boundary'):
            compare(a,a,'test',restored=True)

    def test_missing_region(self):
        with self.assertRaisesRegex(AssertionError,'reference trace schema'):
            records(trace().replace(b'vram_fnv',b'bad',1))
