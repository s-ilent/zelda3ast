"""ROM-free checks for complete original map fixture identity coverage."""
from collections import Counter
import unittest
from full_gate_cases import MAP_CASES_PER_WEEK, map_fixture_sequence, validate_map_rows


class MapContractTests(unittest.TestCase):
    def setUp(self):
        self.rows = [dict(week=str(w), screen=str(sc), fixture=str(f), stage=stage,
                          steps='1', wram_outside_scratch='0', sram='0', vram='0', cgram='0', oam='0')
                     for w, sc, f, stage in map_fixture_sequence(1)]

    def test_complete_map(self):
        self.assertEqual(MAP_CASES_PER_WEEK, 8832)
        validate_map_rows(self.rows, 1, 'map')
        self.assertEqual(len({(r['screen'], r['stage'], r['fixture']) for r in self.rows}), 8832)
        stages = Counter(r['stage'] for r in self.rows)
        self.assertEqual(stages, dict(spotlight=4608, screen=1024, screen_upload=1024, overlay=384,
                                      overlay_upload=384, chain_screen=384, chain_upload=384,
                                      one=128, event=128, four=128, tilemap=128, upload=128))
        four_stages = {'four', 'tilemap', 'upload', 'screen', 'screen_upload', 'chain_screen', 'chain_upload'}
        east = [r for r in self.rows if int(r['screen']) in range(7, 48, 8) and r['stage'] in four_stages]
        self.assertEqual(len(east), 300)
        self.assertEqual(len(self.rows) - len(east), 8532)
        south = [r for r in self.rows if int(r['screen']) >= 55 and r['stage'] in four_stages]
        self.assertEqual(len(south), 450)
        self.assertEqual({int(r['screen']) for r in south}, set(range(55,64)))

    def test_reject_missing_east_fixture(self):
        index = next(i for i, r in enumerate(self.rows) if r['screen'] == '7' and r['stage'] == 'four')
        self.rows.pop(index)
        with self.assertRaisesRegex(AssertionError, 'row count'):
            validate_map_rows(self.rows, 1, 'map')

    def test_reject_duplicate_fixture(self):
        self.rows[1] = self.rows[0].copy()
        with self.assertRaisesRegex(AssertionError, 'fixture sequence'):
            validate_map_rows(self.rows, 1, 'map')

    def test_reject_memory_difference(self):
        self.rows[1]['wram_outside_scratch'] = '1'
        with self.assertRaisesRegex(AssertionError, 'first divergence'):
            validate_map_rows(self.rows, 1, 'map')

    def test_reject_zero_steps(self):
        self.rows[1]['steps'] = '0'
        with self.assertRaisesRegex(AssertionError, 'nonpositive reference steps'):
            validate_map_rows(self.rows, 1, 'map')


if __name__ == '__main__':
    unittest.main()
