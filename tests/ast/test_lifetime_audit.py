import unittest
from pathlib import Path
from lifetime_audit import instrument_bus, instrument_probe, validate_discard_code, parse, STAGES

HERE=Path(__file__).resolve().parent


def fixture():
    # Seven one-frame synthetic fixtures exercise record contracts, not game code.
    rows=[]; lines=['LIFE_BUS_SELFTEST,PASS']
    for i in range(1,8):
        rows.append(dict(identity=str(i),frame='1',wram_raw='1'))
        for stage,pc in STAGES.items():
            lines.append(f'LIFE_BOUNDARY,1,{i},1,{stage},{pc},'+('1,0' if stage=='frame' else '0,0'))
        lines.append(f'LIFE,1,{i},1,frame,exit,808088,0074,01,02,W,8283ac,8283aa,00')
        lines.append(f'OW_FINAL,1,{i},1,0,0,0,0,0,0,0,0000,0000,0000,0000,0000')
    return rows,'\n'.join(lines)


class LifetimeTests(unittest.TestCase):
    def test_instrumentation_anchors(self):
        bus=(HERE.parents[1]/'snes/snes.c').read_text()
        probe=(HERE/'original_overworld_properties_probe.c').read_text()
        self.assertEqual(instrument_bus(bus).count('AstLifeAccess(snes,'),6)
        self.assertEqual(instrument_probe(probe).count('life_boundary(sn,'),6)
        with self.assertRaises(ValueError):instrument_bus(bus.replace('return snes->ram[adr]; // ram mirror','return 0;'))
        with self.assertRaises(ValueError):instrument_probe(probe+'\n#undef main')

    def test_code_guard(self):
        rom=bytearray(0x100000);rom[0xa78:0xa7f]=bytes.fromhex('af ff ff 7f 29 ff 00')
        validate_discard_code(rom)
        rom[0xa7d]=0
        with self.assertRaises(AssertionError):validate_discard_code(rom)

    def test_complete_fixture(self):
        rows,log=fixture();life,hud,bounds,discards=parse(1,rows,log)
        self.assertEqual((len(life),len(hud),len(bounds),len(discards)),(7,0,42,0))

    def test_missing_snapshot(self):
        rows,log=fixture()
        with self.assertRaises(AssertionError):parse(1,rows,log.replace('LIFE_BOUNDARY,1,1,1,palette,82848f,0,0\n',''))

    def test_high_wram_mismatch(self):
        rows,log=fixture()
        with self.assertRaises(AssertionError):parse(1,rows,log.replace('palette,82848f,0,0','palette,82848f,0,1'))

    def test_unobserved_mismatch(self):
        rows,log=fixture()
        with self.assertRaises(AssertionError):parse(1,rows,log.replace('frame,808088,1,0','frame,808088,2,0'))

    def test_wrong_reference_read(self):
        rows,log=fixture()
        with self.assertRaises(AssertionError):parse(1,rows,log.replace('W,8283ac,8283aa,00','R,8283ac,8283aa,00'))

    def test_invalid_host_write(self):
        rows,log=fixture()
        with self.assertRaises(AssertionError):parse(1,rows,log.replace('W,8283ac,8283aa,00','H,000000,000000,00'))

    def test_unknown_not_proof(self):
        rows,log=fixture();life,*_=parse(1,rows,log.replace('W,8283ac,8283aa,00','U,000000,000000,00'))
        self.assertTrue(all(r['access']=='U' for r in life))

    def test_missing_discard_proof(self):
        rows,log=fixture()
        # Give fixture 1 a second frame so the known read can legally occur.
        rows.insert(1,dict(identity='1',frame='2',wram_raw='0'))
        log=log.replace('LIFE_BOUNDARY,1,1,1,exit', 'LIFE_BOUNDARY,1,1,2,frame,808088,0,0\nLIFE_BOUNDARY,1,1,2,exit')
        for stage in ('graphics','palette','actors','properties'):
            log=log.replace(f'LIFE_BOUNDARY,1,1,1,{stage}',f'LIFE_BOUNDARY,1,1,2,{stage}')
        log=log.replace('LIFE,1,1,1,frame,exit,808088,0074,01,02,W,8283ac,8283aa,00', 'LIFE,1,1,1,frame,frame,808088,0000,01,02,R,808a7c,808a78,02')
        with self.assertRaisesRegex(AssertionError,'missing dynamic discard proof'):parse(1,rows,log)
        _,_,_,discard=parse(1,rows,log+'\nLIFE_DISCARD,1,1,1,frame,frame,W,808a8e,808a8c,00')
        self.assertEqual(len(discard),1)


if __name__=='__main__':unittest.main()
