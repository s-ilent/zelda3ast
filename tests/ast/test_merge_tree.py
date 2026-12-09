"""ROM-free controls for exact proposed merge tree validation."""
import unittest
from unittest.mock import patch
from pathlib import Path
from verify_merge_tree import check_merge_tree, verify_merge


class MergeTreeTests(unittest.TestCase):
    def setUp(self):
        self.base, self.head, self.merge, self.tree = [c * 40 for c in '1234']
        self.meta = dict(sha=self.merge, tree=dict(sha=self.tree),
                         parents=[dict(sha=self.base), dict(sha=self.head)])

    def check(self):
        return check_merge_tree(self.tree, self.base, self.head, self.merge, self.meta)

    def test_exact_tree(self):
        self.assertEqual(self.check(), self.tree)

    def test_same_parents_different_tree(self):
        self.meta['tree']['sha'] = '5' * 40
        with self.assertRaisesRegex(ValueError, 'tree differs'):
            self.check()

    def test_stale_base(self):
        self.meta['parents'][0]['sha'] = '5' * 40
        with self.assertRaisesRegex(ValueError, 'parents differ'):
            self.check()

    def test_stale_head(self):
        self.meta['parents'][1]['sha'] = '5' * 40
        with self.assertRaisesRegex(ValueError, 'parents differ'):
            self.check()

    def test_stale_merge(self):
        self.meta['sha'] = '5' * 40
        with self.assertRaisesRegex(ValueError, 'metadata SHA differs'):
            self.check()

    def test_wrong_parent_order(self):
        self.meta['parents'].reverse()
        with self.assertRaisesRegex(ValueError, 'parents differ'):
            self.check()

    def test_bad_oid(self):
        self.tree = 'HEAD'
        with self.assertRaisesRegex(ValueError, 'Invalid tested tree SHA'):
            self.check()

    def test_requires_verified_gate(self):
        with patch('verify_merge_tree.verify', side_effect=ValueError('gate failed')):
            with self.assertRaisesRegex(ValueError, 'gate failed'):
                verify_merge(Path('.'), Path('.'), None, None, self.meta, self.base, self.head, self.merge)


if __name__ == '__main__':
    unittest.main()
