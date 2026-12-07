"""ROM-free contract tests; actual probe execution requires the private corpus."""
import unittest
from dataclasses import replace
from pathlib import Path
from probe_registry import REGISTRY, validate, validate_prefix

class RegistryTests(unittest.TestCase):
    def setUp(self):
        self.spec = replace(REGISTRY['original_world_floor_probe'], counts=(2,2,2,2))
        self.row = dict.fromkeys(self.spec.fields,'0')
        self.row.update(week='1', ref_pc='818813')

    def test_registry_has_source_and_cases(self):
        for name, p in REGISTRY.items():
            with self.subTest(name=name):
                self.assertTrue(Path(__file__).with_name(name+'.c').is_file())
                self.assertEqual(len(p.counts),4)
                self.assertTrue(p.fields)
                self.assertTrue(all(n>=0 for n in p.counts))
                self.assertIn(p.track, 'ABCD')
                self.assertIn(p.wrap, ('','r','rw'))

    def test_valid(self):
        validate(self.spec,1,[self.row,self.row])

    def test_count(self):
        with self.assertRaisesRegex(AssertionError,'row count'):
            validate(self.spec,1,[self.row])

    def test_memory_divergence(self):
        with self.assertRaisesRegex(AssertionError,"first divergence.*2.*vram"):
            validate(self.spec,1,[self.row,dict(self.row,vram='1')])

    def test_missing_region(self):
        row=dict(self.row);del row['sram']
        with self.assertRaisesRegex(AssertionError,'first divergence.*sram'):
            validate(self.spec,1,[row,self.row])

    def test_reference_pc(self):
        with self.assertRaisesRegex(AssertionError,'first divergence.*ref_pc'):
            validate(self.spec,1,[dict(self.row,ref_pc='808088'),self.row])

    def test_wrong_week(self):
        with self.assertRaisesRegex(AssertionError,'first divergence.*week'):
            validate(self.spec,1,[dict(self.row,week='2'),self.row])

    def test_zero_count(self):
        p=REGISTRY['original_movement_probe']
        validate(p,1,[])
        with self.assertRaises(AssertionError):
            validate(replace(p,counts=(1,280,280,560)),1,[])

    def test_dma_channel(self):
        p=replace(REGISTRY['original_nmi_channel_probe'],counts=(1,1,1,1))
        row=dict.fromkeys(p.fields,'0');row.update(week='1',channel_match='0')
        with self.assertRaisesRegex(AssertionError,'channel_match'):
            validate(p,1,[row])

    def test_prefix_records(self):
        p=REGISTRY['original_overworld_actor_probe']
        lines=[f'OW_ACTOR,1,{i},42,2,0,2,0,0,0,0,0012,0034,0056,0000,0000' for i in range(1,8)]
        self.assertEqual(len(validate_prefix(p,1,'\n'.join(lines))),7)
        with self.assertRaisesRegex(AssertionError,'prefix identities'):
            validate_prefix(p,1,'\n'.join(lines[:-1]))
        lines[0]=lines[0].replace(',42,2,0,2,',',42,2,1,2,')
        with self.assertRaisesRegex(AssertionError,'prefix divergence'):
            validate_prefix(p,1,'\n'.join(lines))

if __name__=='__main__':
    unittest.main()
