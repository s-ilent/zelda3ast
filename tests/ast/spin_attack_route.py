"""Input-only variants of retained original CPU frame probes; no new masks."""
import csv
import io
from sword_charge_route import charge_source


def replace(source, edits):
    for old, new in edits:
        assert source.count(old) == 1, old
        source = source.replace(old, new)
    return source


def spin_route_source(source):
    return replace(charge_source(source), [
        ('sword_mode ? 300 : 220', 'sword_mode ? 480 : 220'),
        ('&& !link_pose_for_item && link_player_handler_state==0));', '&& !link_pose_for_item && (link_player_handler_state==0 || link_player_handler_state==3)));'),
        ('sword_mode && free_frames<=48', 'sword_mode && free_frames<=150'),
        ('input=free_frames<=35 ? 1 : 0;', 'input=free_frames<=70 ? 1 : 0;'),
        ('max_charge<48', 'max_charge>=48'),
    ])


def spin_room_source(source):
    return replace(source, [
        ('  assert(native_samples < 2);', '  if (native_samples>=2) return PatrolSample(native_samples++);'),
        ('if (adr == 0x3c && progression) return (uint8)(reference_samples++ * 73 + 29);', 'if (adr == 0x3c) return PatrolSample(reference_samples++);'),
        ('    unsigned hit_mask=0, dead_mask=0;', '    unsigned hit_mask=0, dead_mask=0, spin_hits=0, spin_frames=0, max_charge=0;'),
        ('    uint16 reversed=0,bits=input;', '    if (frame>=445) input = frame<515 ? 1 : frame<540 ? 0x11 : frame<590 ? 0 : frame<620 ? 0x10 : frame<629 ? 0x40 : 0;\n    uint16 reversed=0,bits=input;'),
        ('    scroll |= submodule_index==1;', '    if (link_spin_attack_step_counter>max_charge) max_charge=link_spin_attack_step_counter;\n    if (link_player_handler_state==3) {\n      if (!spin_frames) assert(!hit_mask);\n      spin_frames++;\n    }\n    scroll |= submodule_index==1;'),
        ('if (sprite_hit_timer[k]) hit_mask |= 1u<<k;', 'if (sprite_hit_timer[k]) { hit_mask |= 1u<<k; if (link_player_handler_state==3) spin_hits |= 1u<<k; }'),
        ('    assert(lifted && thrown && broken && scroll && shutter);', '''    assert(lifted && thrown && broken && scroll && shutter);
    assert(spin_frames==33 && max_charge==64 && spin_hits==3 && hit_mask==3 && dead_mask==3);
    assert(drop_mask==1 && collected_mask==1 && native_samples==25 && reference_samples==25);
    assert(!sprite_state[0] && !sprite_state[1] && link_player_handler_state==0);
    assert(g_ram[0xf36f]==initial_health && ScoreGoal()==initial_score+5 && DisplayedScore()==ScoreGoal());
    fprintf(stderr,"SPIN_ROOM_FINAL,%u,%u,%u,%u,%u,%u\\n",spin_frames,max_charge,spin_hits,dead_mask,collected_mask,ScoreGoal()-initial_score);
    snes_free(sn); return 0;'''),
    ])


def validate_frames(rows, week):
    for r in rows:
        assert int(r['week']) == week and int(r['steps']) > 0
        assert r['native_x'] == r['reference_x'] and r['native_y'] == r['reference_y']
        assert r['ref_pc'] == '808088'
        assert all(int(r[k]) == 0 for k in ('wram_outside_scratch', 'sram', 'vram', 'cgram', 'oam'))


def validate_route(week, stdout, stderr):
    rows = list(csv.DictReader(io.StringIO(stdout)))
    assert len(rows) == (5733, 4970, 4655, 2565)[week-1]
    validate_frames(rows, week)
    summaries = [tuple(map(int, line.split(',')[1:])) for line in stderr.splitlines() if line.startswith('CHARGE_FINAL,')]
    assert len(summaries)==7
    for identity, summary in enumerate(summaries, 1):
        free = (249,248,247,348+(identity%2==0))[week-1]
        assert summary == (week,identity,57,57,13,free), summary
        fixture = [r for r in rows if int(r['identity'])==identity]
        assert [int(r['frame']) for r in fixture] == list(range(1,len(fixture)+1))
        assert sum(r['player_state']=='3' for r in fixture)==33
        assert fixture[-1]['module']=='4' and fixture[-1]['submodule']=='0' and fixture[-1]['player_state']=='0'
    return f'week={week} spin_routes=7 logical_frames={len(rows)} spin_frames=231'


def validate_room(stdout, stderr):
    rows = list(csv.DictReader(io.StringIO(stdout)))
    assert len(rows)==655
    validate_frames(rows,1)
    assert [int(r['frame']) for r in rows]==list(range(1,656))
    assert sum(r['player_state']=='3' for r in rows)==33
    assert 'SPIN_ROOM_FINAL,33,64,3,3,1,5' in stderr.splitlines()
    return 'week=1 dungeon_frames=655 spin_frames=33 kills=2 collected=1 score_delta=5'
