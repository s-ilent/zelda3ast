import tempfile
import unittest
from pathlib import Path
from controller_replay import parse_inputs, first_difference, digest, check_file, instrument, parse_states
from perturbation_audit import FIELDS, REGIONS, REF_REGIONS


def inputs():return ''.join(f'1,{i},1,0000\n' for i in range(1,8))


def state(**kw):
    r=dict(week='1',identity='1',frame='1',stage='frame',pc='808088',minsp='01ff',dungeon='1',low='00'*512)
    r.update({k:'0'*16 for k in (*REGIONS,*REF_REGIONS)});r.update(kw);return r


class ControllerReplay(unittest.TestCase):
    def test_valid_input(self):self.assertEqual(len(parse_inputs(inputs(),1)),7)
    def test_wrong_episode(self):
        with self.assertRaises(ValueError):parse_inputs(inputs(),2)
    def test_gap_duplicate_bad_input(self):
        for bad in (inputs().replace('1,1,1','1,1,2'),inputs().replace('1,2,1','1,1,1'),inputs().replace('0000','10000'),inputs().rstrip(),inputs().replace('0000','zzzz')):
            with self.subTest(bad=bad),self.assertRaises(ValueError):parse_inputs(bad,1)
    def test_digest_tamper(self):
        with tempfile.TemporaryDirectory() as t:
            p=Path(t);(p/'input').write_bytes(b'original');entry={'input':digest(b'original')}
            self.assertEqual(check_file(p,entry,'input'),'original');(p/'input').write_bytes(b'modified')
            with self.assertRaises(ValueError):check_file(p,entry,'input')
    def test_first_delta(self):
        a=state();b=state(frame='2');c=state(frame='2',low='0001'+'00'*510,ref_wram='1'*16)
        d=first_difference([a,b],[a,c]);self.assertEqual(d['index'],2);self.assertEqual(d['first_low_wram'],dict(offset='0001',expected='00',actual='01'));self.assertIn('ref_wram',d['fields'])
    def test_missing_extra(self):
        a=state();self.assertIsNone(first_difference([a],[a]));self.assertIsNone(first_difference([a],[])['actual_boundary']);self.assertIsNone(first_difference([],[a])['expected_boundary'])
    def test_bad_anchor(self):
        with self.assertRaises(ValueError):instrument('missing anchors')
    def test_duplicate_checkpoint(self):
        line='PERT_STATE,'+','.join(state()[k] for k in FIELDS)
        with self.assertRaises(AssertionError):parse_states(line+'\n'+line,1,[],False)

if __name__=='__main__':unittest.main()
