"""Temporary-only reference WRAM observation for the original chained probe.

No permanent engine/probe changes. Exact source anchors fail closed if the
instrumentation no longer matches; all original assertions still execute.
"""
from collections import Counter
import hashlib

STAGES = {'frame':'808088', 'exit':'8283c3', 'graphics':'82846a',
          'palette':'82848f', 'actors':'8284b2', 'properties':'82852b'}
NEXT = dict(zip(tuple(STAGES)[1:], (*tuple(STAGES)[2:], 'end')))
FIELDS = 'week identity frame stage next boundary offset native reference access bus_pc opcode_pc value'.split()
BOUNDARY_FIELDS = 'week identity frame stage pc low high'.split()
DISCARD_FIELDS = 'week identity frame stage next access bus_pc opcode_pc value'.split()
HUD_FIELDS = 'week identity invocation frame next entry caller reference access bus_pc opcode_pc value'.split()


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f'lifetime instrumentation requires one exact anchor: {old!r}')
    return text.replace(old,new)


def instrument_bus(text):
    text = replace_once(text,'uint8_t snes_readBBus(Snes* snes, uint8_t adr) {',
        'extern void AstLifeAccess(Snes *, unsigned, bool, uint8_t);\nuint8_t snes_readBBus(Snes* snes, uint8_t adr) {')
    for line,off,write in (
        ('uint8_t ret = snes->ram[snes->ramAdr++];','snes->ramAdr',False),
        ('snes->ram[snes->ramAdr++] = val;','snes->ramAdr',True),
        ('return snes->ram[adr]; // ram mirror','adr',False),
        ('return snes->ram[((bank & 1) << 16) | adr]; // ram','((bank & 1) << 16) | adr',False),
        ('snes->ram[((bank & 1) << 16) | adr] = val; // ram','((bank & 1) << 16) | adr',True),
        ('snes->ram[adr] = val; // ram mirror','adr',True),
    ):
        value = 'val' if write else f'snes->ram[{off}]'
        text=replace_once(text,line,f'AstLifeAccess(snes, {off}, {str(write).lower()}, {value});\n      {line}')
    return text


def instrument_probe(text):
    for old,new in (
        ('#undef main','#undef main\n#include "lifetime_watch.h"'),
        ('cart_load(sn->cart,1,orig,os,0x4000);','cart_load(sn->cart,1,orig,os,0x4000);life_bus_selftest(sn);'),
        ('    sn->astReference=true;','    sn->astReference=true;\n    life_begin(sn,week,id);'),
        ('    fprintf(stderr,"frame %u before:', '    life_current_frame=frame;\n    fprintf(stderr,"frame %u before:'),
        ('    ref_ram[0x1fc]=','    for(unsigned i=0x1fc;i<=0x1ff;i++)life_host_write(i);\n    ref_ram[0x1fc]='),
        ('fflush(stdout);if(out || sram || vram || cgram || oam) return 1;',
         'fflush(stdout);if(out || sram || vram || cgram || oam) return 1;\n    life_boundary(sn,frame,"frame");'),
        ('ZeldaAstOverworldExitPrefix();','ZeldaAstOverworldExitPrefix();life_boundary(sn,life_frame,"exit");'),
        ('ZeldaAstOverworldGraphicsPrefix();','ZeldaAstOverworldGraphicsPrefix();life_boundary(sn,life_frame,"graphics");'),
        ('ZeldaAstOverworldPalettePrefix();','ZeldaAstOverworldPalettePrefix();life_boundary(sn,life_frame,"palette");'),
        ('ZeldaAstOverworldActorPrefix();','ZeldaAstOverworldActorPrefix();life_boundary(sn,life_frame,"actors");'),
        ('ZeldaAstOverworldFinalizeProperties();','ZeldaAstOverworldFinalizeProperties();life_boundary(sn,life_frame,"properties");'),
        ('    fprintf(stderr,"ROOM_EXIT_PASS','    life_end();\n    fprintf(stderr,"ROOM_EXIT_PASS'),
    ):
        text=replace_once(text,old,new)
    return text


def prepare(root, target, here):
    """Patch only the disposable build copy, record transformation hashes."""
    bus=root/'snes/snes.c'
    probe=here/'original_overworld_properties_probe.c'
    orig_bus=bus.read_bytes(); orig_probe=probe.read_bytes()
    bus.write_text(instrument_bus(orig_bus.decode()))
    target.write_text(instrument_probe(orig_probe.decode()))
    digest=lambda b:hashlib.sha256(b).hexdigest()
    return { 'original_bus_sha256':digest(orig_bus), 'instrumented_bus_sha256':digest(bus.read_bytes()),
             'original_probe_sha256':digest(orig_probe), 'instrumented_probe_sha256':digest(target.read_bytes()),
             'observer_sha256':digest((here/'lifetime_watch.h').read_bytes()) }


def validate_discard_code(rom):
    # Pinned original LoROM instruction bytes, not an assumed ALTTP address.
    # LDA $7FFFFF (long), AND #$00FF (16-bit mode verified at runtime).
    assert rom[0x0a78:0x0a7f]==bytes.fromhex('af ff ff 7f 29 ff 00'), 'discard sequence changed'


def parse(week, rows, stderr):
    """Validate completeness at every observed boundary, against the untouched
    comparison's raw mismatch count. The six intervals do not extend past
    the last supported prefix; U at that end is explicitly unknown."""
    life=[];hud=[];bounds=[];discards=[]
    assert stderr.splitlines().count("LIFE_BUS_SELFTEST,PASS")==1
    for line in stderr.splitlines():
        if line.startswith('LIFE,'):
            r=dict(zip(FIELDS,line.split(',')[1:],strict=True));life.append(r)
        elif line.startswith('LIFE_BOUNDARY,'):
            bounds.append(dict(zip(BOUNDARY_FIELDS,line.split(',')[1:],strict=True)))
        elif line.startswith('LIFE_DISCARD,'):
            discards.append(dict(zip(DISCARD_FIELDS,line.split(',')[1:],strict=True)))
        elif line.startswith('LIFE_HUD,'):
            r=dict(zip(HUD_FIELDS,line.split(',')[1:],strict=True));hud.append(r)
    expected={ (int(r['identity']),int(r['frame']),'frame'):int(r['wram_raw']) for r in rows }
    last={int(r['identity']):int(r['frame']) for r in rows}
    for line in stderr.splitlines():
        if line.startswith('OW_FINAL,'):
            x=line.split(',');identity=int(x[2]);expected[(identity,last[identity],'properties')]=int(x[4])
    counts=Counter(); seen=set(); raw_reads=set()
    for r in life:
        i,f,stage=int(r['identity']),int(r['frame']),r['stage'];k=i,f,stage
        off=int(r['offset'],16)
        assert r['week']==str(week) and i in last and 1<=f<=last[i] and 0<=off<512
        assert stage in STAGES and r['boundary']==STAGES[stage] and r['native']!=r['reference']
        if stage=='frame':assert r['next']==('frame' if f<last[i] else 'exit')
        else:assert r['next']==NEXT[stage] and f==last[i]
        assert r['access'] in ('R','W','H','U') and (k,off) not in seen
        if r['access']=='R':
            assert r['value']==r['reference'], ('read changed before observed access',r)
            if off==0 and r['opcode_pc']=='808a78' and r['bus_pc']=='808a7c':raw_reads.add(k)
        if r['access']=='H':assert 0x1fc<=off<=0x1ff and r['next']=='frame'
        if r['access'] in ('H','U'):assert r['bus_pc']==r['opcode_pc']=='000000'
        if r['next']=='end':assert r['access']=='U'
        seen.add((k,off));counts[k]+=1
    assert all(counts[k]==n for k,n in expected.items()), ('incomplete low WRAM coverage',week,[(k,counts[k],n) for k,n in expected.items() if counts[k]!=n][:3])
    # Validate the ordering of the explicit snapshots, including intermediate
    # boundaries even if they report zero mismatches.
    ordered=[]
    for i in range(1,8):
        ordered.extend((i,f,'frame') for f in range(1,last[i]+1))
        ordered.extend((i,last[i],s) for s in tuple(STAGES)[1:])
    assert [(int(r['identity']),int(r['frame']),r['stage']) for r in bounds]==ordered
    for r in bounds:
        k=int(r['identity']),int(r['frame']),r['stage']
        assert r['week']==str(week) and r['pc']==STAGES[r['stage']]
        assert int(r['low'])==counts[k] and int(r['high'])==0, ('unobserved WRAM mismatch',r)
        if k in expected:assert int(r['low'])==expected[k]
    verified=set()
    for r in discards:
        k=int(r['identity']),int(r['frame']),r['stage']
        assert r['week']==str(week) and k in raw_reads and k not in verified
        assert r['stage']=='frame' and r['next']=='frame' and r['access'] in ('R','W','U')
        if r['access']=='U':assert r['bus_pc']==r['opcode_pc']=='000000'
        verified.add(k)
    assert verified==raw_reads, 'missing dynamic discard proof'

    hud_counts=Counter()
    for r in hud:
        i=int(r['identity']);hud_counts[i]+=1
        assert r['week']==str(week) and i in last and int(r['invocation'])==hud_counts[i]
        assert 1<=int(r['frame'])<=last[i]
        assert r['entry']==('8ab728' if week<3 else '8ab726')
        assert r['access'] in ('R','W','U') and r['next'] in ('next-hud-return','end')
        if r['access']=='R':assert r['value']==r['reference']
    return life,hud,bounds,discards


def summarize(life,hud):
    counts=Counter((r['stage'],r['offset'],r['access']) for r in life)
    groups=Counter((r['stage'],r['access']) for r in life)
    hud_counts=Counter((r['caller'],r['access']) for r in hud)
    return ( [dict(stage=s,offset=o,access=a,observations=n) for (s,o,a),n in sorted(counts.items())],
             [dict(stage=s,access=a,observations=n) for (s,a),n in sorted(groups.items())],
             [dict(caller=c,access=a,observations=n) for (c,a),n in sorted(hud_counts.items())] )
