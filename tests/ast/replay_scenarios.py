"""Explicit scenario adapters for private controller replay.

Scenario code owns fixture construction, controller policy and differential
acceptance. The recorder never initializes or restores game state.
"""
from dataclasses import dataclass
from itertools import groupby
from typing import Callable

from lifetime_audit import STAGES, replace_once
from perturbation_audit import PREFIX_KEYS, validate_trace
from probe_registry import REGISTRY, validate
from verification_integrity import read_csv


@dataclass(frozen=True)
class Scenario:
    name: str
    fixture: str
    probe: str
    weeks: tuple[int, ...]
    cases: Callable[[int], tuple[int, ...]]
    case_id: Callable[[dict], int]
    stage_pcs: tuple[tuple[str, str], ...]
    frame_limit: int
    instrument: Callable[[str], str]
    validate: Callable[[int, list, list], None]
    decode_case: Callable[[int], dict]
    timeout: int = 480
    dependencies: tuple[str, ...] = ('compare_probe.c', 'replay_watch.h', 'perturbation_watch.h')
    link_flags: tuple[str, ...] = ('-Wl,--wrap=cart_read,--wrap=cart_write',)
    prefix_marker: str | None = None
    prefix_fields: tuple[str, ...] = ()

    @property
    def stages(self):
        return dict(self.stage_pcs)

    @property
    def prefix_stages(self):
        return tuple(self.stages)[1:]

    @property
    def files(self):
        # Keep E08's existing room-exit manifest provenance intact.
        return (self.probe+'.c', *self.dependencies)

    def parse_prefixes(self, stderr):
        if self.prefix_marker is None:
            return []
        return [dict(zip(self.prefix_fields,line.split(',')[1:],strict=True))
                for line in stderr.splitlines() if line.startswith(self.prefix_marker+',')]

    def load_prefixes(self, raw):
        if self.prefix_marker is None:
            if raw:raise ValueError('unexpected prefix file content')
            return []
        rows=read_csv(raw)
        if any(set(r)!=set(self.prefix_fields) for r in rows):raise ValueError('invalid prefix schema')
        return rows

    def command(self, exe, t, assets, week):
        return [str(exe), str(t/f'original{week}.bs'), str(assets), str(week), str(t/f'supplement{week}.sfc')]


def instrument_frames(text, case_expression):
    """Insert observations and input choice at exact existing probe anchors."""
    for old,new in (
        ('#undef main','#undef main\n#include "replay_watch.h"'),
        ('assert(argc==5);','assert(argc==5); replay_init();'),
        ('    uint16 reversed=0,bits=input;', f'    if(frame==1) perturb_snapshot(sn,week,{case_expression},0,"initial",minsp,route!=kAstWorldLoad_Overworld);\n    input=replay_input(week,{case_expression},frame,input);\n    uint16 reversed=0,bits=input;'),
        ('    ZeldaRunFrameInternal(input,1);',f'    ZeldaRunFrameInternal(input,1);\n    perturb_snapshot(sn,week,{case_expression},frame,"frame",minsp,route!=kAstWorldLoad_Overworld);'),
        ('  snes_free(sn);return 0;','  replay_finish();snes_free(sn);return 0;'),
    ):
        text=replace_once(text,old,new)
    return text


def instrument_room(text):
    text=instrument_frames(text,'id')
    for call,stage in zip(('ExitPrefix','GraphicsPrefix','PalettePrefix','ActorPrefix','FinalizeProperties'),tuple(STAGES)[1:],strict=True):
        old=f'ZeldaAstOverworld{call}();'
        text=replace_once(text,old,old+f'perturb_snapshot(sn,week,id,perturb_frame,"{stage}",minsp,true);')
    return text


def validate_room(week, rows, prefixes):
    validate_trace(week,rows,'\n'.join('OW_FINAL,'+','.join(r[k] for k in PREFIX_KEYS) for r in prefixes))


def movement_case(row):
    # Stable bijection of original avatar identity and save fixture number.
    i,f=int(row['identity']),int(row['fixture'])
    if not (1<=i<=7 and 0<=f<8):raise ValueError('invalid movement fixture')
    return (i-1)*8+f+1


def movement_cases(week):
    if week not in (2,3,4):raise ValueError('no movement replay fixture for episode')
    return tuple((i-1)*8+f+1 for i in range(1,8) for f in ((2,5) if week==4 else (5,)))


def decode_movement(case):
    i,f=divmod(case-1,8)
    return dict(identity=i+1,fixture=f)


def validate_movement(week,rows,prefixes):
    assert not prefixes, 'unexpected movement prefix records'
    validate(REGISTRY['original_movement_probe'],week,rows)
    groups=[(case,list(g)) for case,g in groupby(rows,movement_case)]
    assert tuple(case for case,_ in groups)==movement_cases(week),'movement fixture order'
    assert all([int(r['frame']) for r in g]==list(range(1,41)) for _,g in groups),'movement fixture frame sequence'


ROOM_EXIT=Scenario('room-exit','original-room-exit-properties-v1','original_overworld_properties_probe',
                   (1,2,3,4),lambda week:tuple(range(1,8)),lambda row:int(row['identity']),
                   tuple(STAGES.items()),1500,instrument_room,validate_room,
                   lambda case:dict(identity=case,fixture=2),prefix_marker='OW_FINAL',prefix_fields=tuple(PREFIX_KEYS))
MOVEMENT=Scenario('movement','original-movement-v1','original_movement_probe',
                  (2,3,4),movement_cases,movement_case,(('frame','808088'),),40,
                  lambda text:instrument_frames(text,'((id-1)*8+f+1)'),validate_movement,decode_movement)
SCENARIOS={s.name:s for s in (ROOM_EXIT,MOVEMENT)}
