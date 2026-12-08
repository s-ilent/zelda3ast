import unittest
from perturbation_audit import compare, masked, parse, targets, REGIONS, REF_REGIONS


def state(**kw):
    r=dict(week='1',identity='1',frame='1',stage='frame',pc='808088',minsp='01d0',dungeon='1',low='00'*512)
    r.update({k:'00'*8 for k in (*REGIONS,*REF_REGIONS)})
    r.update(kw);return r


def change(r,offset,value):
    b=bytearray.fromhex(r['low']);b[offset]=value;return dict(r,low=b.hex())


class PerturbationTests(unittest.TestCase):
    def test_targets(self):
        self.assertEqual(len(targets(1,True)),16)
        self.assertEqual(targets(3,True),{0x74,0x75})
        self.assertEqual(len(targets(4,True)),24)
        self.assertEqual(len(targets(4,False)),17)
        self.assertFalse(masked(0x7c,0x1d0,False))
        self.assertTrue(masked(0x7c,0x1d0,True))
        self.assertFalse(masked(0x1d0,0x1d0,True))
        self.assertTrue(masked(0x1d1,0x1d0,True))
    def test_target_and_masked_propagation(self):
        a=state();b=change(change(a,0,255),0x74,1)
        c,f,addresses=compare([a],[b],1)
        self.assertEqual(c['target_bytes'],1)
        self.assertEqual(c['other_masked_bytes'],1)
        self.assertNotIn('compared_bytes',c)
        self.assertEqual(f['other_masked']['offset'],'0074')
        self.assertEqual(len(addresses),2)
    def test_compared_divergence(self):
        a=state();b=change(a,0x1b,1);b['vram']='ff'*8
        c,f,_=compare([a],[b],1)
        self.assertEqual(c['compared_bytes'],1)
        self.assertEqual(c['vram_boundaries'],1)
        self.assertEqual(f['compared']['offset'],'001b')
    def test_reference_change_rejected(self):
        with self.assertRaises(AssertionError):compare([state()],[state(ref_wram='ff'*8)],1)
    def test_boundary_change_rejected(self):
        with self.assertRaises(AssertionError):compare([state()],[state(frame='2')],1)
    def test_missing_snapshot_rejected(self):
        with self.assertRaises(AssertionError):parse(1,1,'',[],False)
    def test_injection_count_rejected(self):
        from perturbation_audit import FIELDS
        raw='PERT_STATE,'+','.join(state()[k] for k in FIELDS)+'\nPERT_APPLY,1,1,1,frame,15'
        with self.assertRaises(AssertionError):parse(1,1,raw,[],False)

if __name__=='__main__':unittest.main()
