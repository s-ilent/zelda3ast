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

    def passing_full(self):
        from verify_gate_report import COUNTS, REQUIRED_CASES
        names = ('us-native.raw', 'us-diff.raw')
        return dict(status='PASS', suite='full', mandatory_gate=True,
                    source_files_sha256='fingerprint', counts=dict(COUNTS),
                    cases=[dict(test=name, status='EXECUTED', returncode=0)
                           for name in sorted(REQUIRED_CASES | {'pristine-' + n for n in names})],
                    pristine_upstream=dict(traces=[
                        dict(test=n, status='PASS', upstream_sha256='a'*64,
                             candidate_sha256='a'*64, retained_sha256='a'*64,
                             first_difference=None) for n in names]))

    def test_expanded_gate_accepted(self):
        validate_report(self.passing_full(), 'full')

    def test_missing_world_coverage_rejected(self):
        report = self.passing_full()
        report['counts'].pop('entrance_activation_cases')
        with self.assertRaisesRegex(ValueError, 'Incomplete mandatory gate'):
            validate_report(report, 'full')

    def test_missing_sword_coverage_rejected(self):
        report = self.passing_full()
        report['counts'].pop('sword_frames')
        with self.assertRaisesRegex(ValueError, 'Incomplete mandatory gate'):
            validate_report(report, 'full')

    def test_missing_sword_execution_rejected(self):
        report = self.passing_full()
        report['cases'] = [c for c in report['cases'] if c['test'] != 'starting-room-sword-w4-s3']
        with self.assertRaisesRegex(ValueError, 'Incomplete mandatory or pristine executions'):
            validate_report(report, 'full')

    def test_missing_and_duplicate_execution_rejected(self):
        report = self.passing_full()
        report['cases'][-1] = report['cases'][0]
        with self.assertRaisesRegex(ValueError, 'Incomplete mandatory or pristine executions'):
            validate_report(report, 'full')

    def test_failed_execution_rejected(self):
        report = self.passing_full()
        report['cases'][0]['returncode'] = 1
        with self.assertRaisesRegex(ValueError, 'Incomplete mandatory or pristine executions'):
            validate_report(report, 'full')

    def test_pristine_trace_divergence_rejected(self):
        report = self.passing_full()
        report['pristine_upstream']['traces'][0]['candidate_sha256'] = 'b'*64
        with self.assertRaisesRegex(ValueError, 'Pristine upstream control trace mismatch'):
            validate_report(report, 'full')

    def test_pristine_trace_identity_rejected(self):
        report = self.passing_full()
        report['pristine_upstream']['traces'][1] = report['pristine_upstream']['traces'][0]
        with self.assertRaisesRegex(ValueError, 'Missing pristine upstream control traces'):
            validate_report(report, 'full')


if __name__ == '__main__':
    unittest.main()
