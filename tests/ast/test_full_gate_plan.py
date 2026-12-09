"""ROM-free checks for mandatory parallel scheduling."""
from pathlib import Path
import unittest
from full_gate_cases import initial_specs, sword_specs, SWORD_CASES

class GatePlanTests(unittest.TestCase):
    def test_initial_plan_exact_commands_and_order(self):
        t=Path('/build');src=t/'zelda3';assets=src/'zelda3_assets.dat'
        expected=[]
        for w in range(5):
            rom=t/f'original{w}.bs' if w else src/'zelda3.sfc'
            for kind,timeout in [('exit',90),('collision',90)]+([('scroll',120),('map',180),('properties',480)] if w else []):
                args=[str(t/f'original_overworld_{kind}_probe'),str(rom),str(assets),str(w)]
                if kind=='properties':args.append(str(t/f'supplement{w}.sfc'))
                expected.append((f'overworld-{kind}-w{w}',args,dict(capture_output=True,text=True,timeout=timeout)))
        self.assertEqual(len(expected),22)
        self.assertEqual(list(initial_specs(t,src,assets,'full')),expected)
        self.assertEqual(list(initial_specs(t,src,assets,'base')),expected[:2])
    def test_sword_plan_exact_commands_and_order(self):
        t=Path('/build');assets=t/'zelda3_assets.dat'
        specs=list(sword_specs(t,assets))
        self.assertEqual(len(specs),12)
        self.assertEqual({s[0] for s in specs}, SWORD_CASES)
        for i,(label,args,kwargs) in enumerate(specs):
            w,s=divmod(i,3);w+=1;s+=1
            self.assertEqual(label,f'starting-room-sword-w{w}-s{s}')
            self.assertEqual(args,[str(t/'original_overworld_properties_probe'),str(t/f'original{w}.bs'),str(assets),str(w),str(t/f'supplement{w}.sfc'),str(s)])
            self.assertEqual(kwargs,dict(capture_output=True,text=True,timeout=480))
if __name__=='__main__':unittest.main()
