import unittest
from verification_integrity import (read_csv, validate_exit_identities, validate_room_identities,
                                    validate_prefix_identities, failure_summary)
from run_mutations import MUTATIONS, classify


class IntegrityTests(unittest.TestCase):
    def test_duplicate_header(self):
        with self.assertRaisesRegex(AssertionError,'duplicate CSV header'):
            read_csv('week,week\n1,2')

    def test_malformed_row(self):
        with self.assertRaisesRegex(AssertionError,'malformed CSV row'):
            read_csv('week,fixture\n1')

    def test_exit_identity(self):
        rows=[dict(week='1',exit_index=str(i),fixture=str(f)) for i in range(31) for f in range(8)]
        validate_exit_identities(rows,1)
        rows[1]=rows[0]
        with self.assertRaisesRegex(AssertionError,'exit fixture sequence'):
            validate_exit_identities(rows,1)

    def test_room_identity(self):
        rows=[dict(week='1',identity=str(i),fixture='2',frame=str(f)) for i in range(1,8) for f in range(1,3)]
        validate_room_identities(rows,1)
        rows[1]['frame']='1'
        with self.assertRaisesRegex(AssertionError,'room frame sequence'):
            validate_room_identities(rows,1)

    def test_prefix_identity(self):
        rows=[dict(week='1',identity=str(i)) for i in range(1,8)]
        validate_prefix_identities(rows,1)
        rows[-1]['identity']='6'
        with self.assertRaisesRegex(AssertionError,'prefix fixture sequence'):
            validate_prefix_identities(rows,1)

    def test_diagnostics(self):
        d=failure_summary(b'week,ref_pc\n1,808088\n',b'noise\nOW WRAM 00094 08 09\nWRAM 00095 01 00\nOW_FINAL,1,1\n')
        self.assertEqual(d['observed_reference_pc'],'808088')
        self.assertEqual(d['first_reported_difference_by_region']['WRAM']['offset'],'00094')
        self.assertEqual(d['last_prefix_record'],'OW_FINAL,1,1')

    def test_prefix_diagnostics_ignores_prior_allowed_scratch(self):
        d=failure_summary('week,ref_pc\n1,808088\n','WRAM 00074 00 9c\nOW WRAM 00094 08 09\nOW_FINAL,1,1,42,3,1,2,0,0,0,0,0012,0034,0056,0000,0000\n')
        self.assertTrue(d['failed_prefix'])
        self.assertEqual(d['first_reported_difference_by_region']['WRAM']['offset'],'00094')
        self.assertIsNone(d['observed_reference_pc'])
        self.assertEqual(d['last_emitted_reference_pc'],'808088')
        self.assertEqual(d['expected_prefix_reference_pc'],'82852b')

    def test_mutation_classification(self):
        m=MUTATIONS[0]
        self.assertEqual(classify({'status':'PASS'},0,m),'SURVIVED')
        self.assertEqual(classify({'status':'FAIL','cases':[]},1,m),'ERROR')
        c={'test':m.case,'status':'FAILED','diagnostics':{'first_reported_difference_by_region':{m.region:{'offset':m.offset}}}}
        self.assertEqual(classify({'status':'FAIL','cases':[c]},1,m),'DETECTED')
        c['diagnostics']['first_reported_difference_by_region'][m.region]['offset']='fffff'
        self.assertEqual(classify({'status':'FAIL','cases':[c]},1,m),'ERROR')


if __name__=='__main__':unittest.main()
