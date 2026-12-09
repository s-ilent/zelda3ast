"""Controller-only wall tapping variant of the original room-exit probe."""
import csv
import io
from sword_charge_route import charge_source
from spin_attack_route import replace, validate_frames


def wall_route_source(source):
    return replace(charge_source(source), [
        ('sword_mode ? 300 : 220', 'sword_mode ? 550 : 220'),
        ('sword_mode && free_frames<=48', 'sword_mode && free_frames<=120'),
        ('input=free_frames<=35 ? 1 : 0;',
         'input=free_frames<=60 ? (week==2?0x40:0x80) : free_frames<=110 ? (week==2?0x41:0x81) : 0;'),
        ('unsigned charged_frames=0, max_charge=0;',
         'unsigned charged_frames=0, max_charge=0, wall_frames=0, wall_taps=0; bool wall_live=false;'),
        ('if (button_b_frames==9 && link_spin_attack_step_counter)', '''bool wall_now=false;
      for (int k=0;k<10;k++) wall_now |= ancilla_type[k]==0x1b;
      if (wall_now && !wall_live) {
        assert((bitmask_of_dragstate & 9) && button_b_frames==10);
        wall_taps++;
      }
      wall_frames += wall_now;
      wall_live=wall_now;
      if (button_b_frames==9 && link_spin_attack_step_counter)'''),
        ('assert(swing_starts==1 && swing_ends==1 && swing_calls && charged_frames && max_charge<48);',
         '''assert(swing_starts==1 && swing_ends==1 && swing_calls);
      assert(wall_taps==(week==2?2:3) && wall_frames==wall_taps*5 && !wall_live);
      fprintf(stderr,"WALL_FINAL,%u,%u,%u,%u,%u\\n",week,id,wall_taps,wall_frames,free_frames);'''),
    ])


def validate_wall_route(week, stdout, stderr):
    rows = list(csv.DictReader(io.StringIO(stdout)))
    assert len(rows) == (5859,5054,4487,2387)[week-1]
    validate_frames(rows, week)
    assert all(int(r['player_oam_scratch']) == 0 for r in rows)
    summaries = [tuple(map(int,line.split(',')[1:])) for line in stderr.splitlines() if line.startswith('WALL_FINAL,')]
    assert len(summaries)==7
    taps = 2 if week==2 else 3
    for identity,summary in enumerate(summaries,1):
        assert summary == (week,identity,taps,taps*5,(267,260,223,323)[week-1]), summary
        fixture=[r for r in rows if int(r['identity'])==identity]
        assert [int(r['frame']) for r in fixture]==list(range(1,len(fixture)+1))
        assert fixture[-1]['module']=='4' and fixture[-1]['submodule']=='0' and fixture[-1]['player_state']=='0'
    return f'week={week} wall_routes=7 logical_frames={len(rows)} wall_taps={taps*7} wall_frames={taps*35}'
