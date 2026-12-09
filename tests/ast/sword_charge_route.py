"""Opt-in charge input variant of the retained starting-room frame probe.

Keep the original gate probe byte-identical; refuse anchor drift. No new
comparison exclusions or changes to production dispatch. The PPU counter
sample is an independent fixture input, not a reference output.
"""
import csv
import io


def charge_source(source):
    edits = [
        ('int main(int argc, char **argv) {', '''static unsigned native_reads, reference_reads;
static uint8 ChargeCounter(void *unused) { return (uint8)(native_reads++ * 73 + 29); }
uint8_t __real_ppu_read(Ppu *, uint8_t);
uint8_t __wrap_ppu_read(Ppu *p, uint8_t adr) {
  if (adr == 0x3c) return (uint8)(reference_reads++ * 73 + 29);
  return __real_ppu_read(p, adr);
}
int main(int argc, char **argv) {'''),
        ('assert(ZeldaConfigureAstCampaign(orig,os,week));', 'assert(ZeldaConfigureAstCampaign(orig,os,week)); Sprite_SetAstCounterSource(ChargeCounter,NULL);'),
        ('    snes_reset(sn,true);', '    native_reads=reference_reads=0;\n    snes_reset(sn,true);'),
        ('    unsigned swing_starts=0,', '    unsigned charged_frames=0, max_charge=0;\n    unsigned swing_starts=0,'),
        ('input=(free_frames<=3 || (free_frames>=25 && free_frames<=27)) ? 1 : 0;', 'input=free_frames<=35 ? 1 : 0;'),
        ('      bool swinging = (button_mask_b_y & 0x80) != 0;', '''      if (button_b_frames==9 && link_spin_attack_step_counter) charged_frames++;
      if (link_spin_attack_step_counter>max_charge) max_charge=link_spin_attack_step_counter;
      assert(native_reads==reference_reads);
      bool swinging = (button_mask_b_y & 0x80) != 0;'''),
        ('assert(swing_starts==2 && swing_ends==2 && swing_calls);', '''assert(swing_starts==1 && swing_ends==1 && swing_calls && charged_frames && max_charge<48);
      fprintf(stderr,"CHARGE_FINAL,%u,%u,%u,%u,%u,%u\\n",week,id,charged_frames,max_charge,native_reads,free_frames);'''),
    ]
    for old, new in edits:
        assert source.count(old) == 1, f'Charge route anchor drift: {old}'
        source = source.replace(old, new)
    return source


def validate_route(week, stdout, stderr):
    rows = list(csv.DictReader(io.StringIO(stdout)))
    assert len(rows) == (5019, 4256, 3941, 1851)[week - 1]
    summaries = [tuple(map(int, line.split(',')[1:])) for line in stderr.splitlines() if line.startswith('CHARGE_FINAL,')]
    assert len(summaries) == 7
    for identity, summary in enumerate(summaries, 1):
        free_frames = (147, 146, 145, 246 + (identity % 2 == 0))[week - 1]
        assert summary == (week, identity, 22, 22, 4, free_frames), summary
        fixture = [r for r in rows if int(r['identity']) == identity]
        assert [int(r['frame']) for r in fixture] == list(range(1, len(fixture) + 1))
        assert fixture[-1]['module'] == '4' and fixture[-1]['submodule'] == '0'
        assert int(fixture[-1]['free_frames']) == free_frames
    for row in rows:
        assert int(row['week']) == week and int(row['steps']) > 0
        assert row['native_x'] == row['reference_x'] and row['native_y'] == row['reference_y']
        assert row['ref_pc'] == '808088'
        assert all(int(row[k]) == 0 for k in ('wram_outside_scratch', 'sram', 'vram', 'cgram', 'oam'))
    return f'week={week} route_fixtures=7 logical_frames={len(rows)} charge_frames=154'
