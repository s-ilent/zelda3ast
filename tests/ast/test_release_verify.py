import unittest
from run_release_verify import stages, validate_report


class ReleaseVerifyTests(unittest.TestCase):
    def test_primary_stages_first(self):
        for extended in (False, True):
            for complete in (False, True):
                plan = stages(extended, complete)
                self.assertEqual([x[1] for x in plan[:3]], ['full','matching','restored-matching'])
                self.assertEqual(plan[1][2][-1], '0' if complete else '600')

    def test_nonpassing_report_rejected(self):
        with self.assertRaises(ValueError):
            validate_report({'status':'RUNNING','suite':'full'},'full')

    def test_empty_matching_rejected(self):
        with self.assertRaises(ValueError):
            validate_report({'status':'PASS','suite':'matching'},'matching')

    def test_empty_restored_matching_rejected(self):
        with self.assertRaises(ValueError):
            validate_report({'status':'PASS','suite':'restored-matching'},'restored-matching')

    def test_different_source_rejected(self):
        with self.assertRaises(ValueError):
            validate_report({'status':'PASS','suite':'historical','source_files_sha256':'different'},'historical','expected')

    def test_legacy_counts_required(self):
        with self.assertRaises(ValueError):
            validate_report({'status':'PASS','suite':'full','mandatory_gate':True,'counts':{}},'full')


if __name__ == '__main__':
    unittest.main()
