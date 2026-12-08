"""Controlled native-only scratch perturbation in the chained original probe."""
from collections import Counter
import hashlib
import os
import subprocess
from lifetime_audit import STAGES, replace_once
from verification_integrity import read_csv, validate_room_identities, validate_prefix_identities

MODES = {'control':0, 'low-complement':1, 'low-alternating':2, 'oam-complement':3, 'temporary-complement':4}
FIELDS = 'week identity frame stage pc minsp dungeon low high sram vram cgram oam ref_wram ref_sram ref_vram ref_cgram ref_oam'.split()
APPLY_FIELDS = 'week identity frame stage count'.split()
REGIONS = ('high','sram','vram','cgram','oam')
REF_REGIONS = ('ref_wram','ref_sram','ref_vram','ref_cgram','ref_oam')
COUNTS = {1:4683,2:3920,3:3605,4:1515}
PREFIX_KEYS = 'week identity steps wram_raw wram_outside_scratch player_oam_scratch sram vram cgram oam screen x y scroll_x scroll_y'.split()


def instrument(text):
    text=replace_once(text,'#undef main','#undef main\n#include "perturbation_watch.h"')
    text=replace_once(text,'assert(argc==5);','assert(argc==5); perturb_init();')
    text=replace_once(text,'    ZeldaRunFrameInternal(input,1);','    ZeldaRunFrameInternal(input,1);\n    perturb_snapshot(sn,week,id,frame,"frame",minsp,route!=kAstWorldLoad_Overworld);')
    text=replace_once(text,'fflush(stdout);if(out || sram || vram || cgram || oam) return 1;',
        'fflush(stdout);if(out || sram || vram || cgram || oam) return 1;\n    perturb_apply(week,id,frame,"frame",route!=kAstWorldLoad_Overworld);')
    for call,stage in zip(('ExitPrefix','GraphicsPrefix','PalettePrefix','ActorPrefix','FinalizeProperties'),tuple(STAGES)[1:],strict=True):
        old=f'ZeldaAstOverworld{call}();'
        new=old+f'perturb_snapshot(sn,week,id,perturb_frame,"{stage}",minsp,true);'
        if stage!='properties':new+=f'perturb_apply(week,id,perturb_frame,"{stage}",true);'
        text=replace_once(text,old,new)
    return text


def prepare(target,here):
    source=here/'original_overworld_properties_probe.c'
    target.write_text(instrument(source.read_text()))
    return {p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in (source,target,here/'perturbation_watch.h')}


def key(r):return int(r['identity']),int(r['frame']),r['stage']


def targets(mode,dungeon):
    if mode in (1,2):return set(range(16))
    if mode==3:return {0x74,0x75}
    if mode==4:return set(range(0xbd,0xce)) | (set(range(0x7c,0x80))|set(range(0xb7,0xba)) if dungeon else set())
    return set()


def masked(i,minsp,dungeon):
    return i<16 or i in (0x74,0x75) or i in targets(4,dungeon) or minsp<i<=0x1ff


def parse(week,mode,stderr,rows,complete=True):
    states=[];applied=[]
    for line in stderr.splitlines():
        if line.startswith('PERT_STATE,'):states.append(dict(zip(FIELDS,line.split(',')[1:],strict=True)))
        if line.startswith('PERT_APPLY,'):applied.append(dict(zip(APPLY_FIELDS,line.split(',')[1:],strict=True)))
    assert states, 'missing perturbation snapshots'
    last={int(r['identity']):int(r['frame']) for r in rows}
    ordered=[]
    if complete:
        for identity in range(1,8):
            ordered.extend((identity,f,'frame') for f in range(1,last[identity]+1))
            ordered.extend((identity,last[identity],s) for s in tuple(STAGES)[1:])
        assert list(map(key,states))==ordered,'incomplete snapshot sequence'
    assert len(set(map(key,states)))==len(states)
    for r in states:
        assert r['week']==str(week) and r['pc']==STAGES[r['stage']] and r['dungeon'] in ('0','1')
        assert len(bytes.fromhex(r['low']))==512 and 0<=int(r['minsp'],16)<=511
        assert all(len(bytes.fromhex(r[k]))==8 for k in (*REGIONS,*REF_REGIONS))
    expected=[r for r in states if r['stage']!='properties']
    if not complete:expected=expected[:len(applied)]
    assert list(map(key,applied))==list(map(key,expected)),'missing or extra perturbation injections'
    for a,r in zip(applied,expected,strict=True):
        assert a['week']==str(week) and int(a['count'])==len(targets(mode,r['dungeon']=='1'))
    return states,applied


def compare(control,variant,mode):
    """Exact low-WRAM comparison; high WRAM and PPU/SRAM use FNV64 digests.
    Cumulative interventions: a first divergence is not individual-byte causality."""
    counts=Counter();first={};addresses=Counter()
    assert len(variant)<=len(control)
    for a,b in zip(control,variant):
        assert key(a)==key(b),'boundary sequence differs'
        assert all(a[k]==b[k] for k in ('week','pc','minsp','dungeon',*REF_REGIONS)),('reference or fixture diverged',key(a))
        low_a,low_b=bytes.fromhex(a['low']),bytes.fromhex(b['low']); target=targets(mode,b['dungeon']=='1')
        groups={'target':[], 'other_masked':[], 'compared':[]}
        for i,(x,y) in enumerate(zip(low_a,low_b,strict=True)):
            if x==y:continue
            group='compared' if not masked(i,int(b['minsp'],16),b['dungeon']=='1') else 'target' if i in target else 'other_masked'
            groups[group].append(i);addresses[(b['stage'],group,i)]+=1
        for group,offsets in groups.items():
            if offsets:
                counts[group+'_boundaries']+=1;counts[group+'_bytes']+=len(offsets)
                i=offsets[0];first.setdefault(group,dict(identity=b['identity'],frame=b['frame'],stage=b['stage'],offset=f'{i:04x}',control=f'{low_a[i]:02x}',variant=f'{low_b[i]:02x}'))
        for region in REGIONS:
            if a[region]!=b[region]:
                counts[region+'_boundaries']+=1;first.setdefault(region,dict(identity=b['identity'],frame=b['frame'],stage=b['stage'],control=a[region],variant=b[region]))
        counts['snapshots']+=1
    return dict(counts),first,[dict(stage=s,group=g,offset=f'{i:04x}',observations=n) for (s,g,i),n in sorted(addresses.items())]


def validate_trace(week,rows,stderr):
    validate_room_identities(rows,week)
    assert len(rows)==COUNTS[week]
    assert all(r['native_x']==r['reference_x'] and r['native_y']==r['reference_y'] and r['ref_pc']=='808088' and all(r[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for r in rows)
    for identity in range(1,8):
        rr=[r for r in rows if r['identity']==str(identity)]
        assert rr[-1]['module']=='4' and rr[-1]['submodule']=='0' and sum(r['module']=='11' for r in rr)==18
    prefixes=[dict(zip(PREFIX_KEYS,x.split(',')[1:],strict=True)) for x in stderr.splitlines() if x.startswith('OW_FINAL,')]
    validate_prefix_identities(prefixes,week)
    assert all(all(r[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for r in prefixes)
    return prefixes


def execute(exe,t,assets,out,report,capture,save_report,write_rows):
    summaries=[];all_addresses=[];baseline_rows=[];baseline_prefixes=[]
    for week in range(1,5):
        control=None;control_rows=None;control_prefixes=None
        for name,mode in MODES.items():
            label=f'perturb-{name}-w{week}'
            env=dict(os.environ,AST_PERTURB_MODE=str(mode))
            cmd=[str(exe),str(t/f'original{week}.bs'),str(assets),str(week),str(t/f'supplement{week}.sfc')]
            try:r=capture(label,cmd,capture_output=True,text=True,timeout=480,env=env)
            except subprocess.CalledProcessError as exc:
                if not mode or exc.returncode!=1:raise
                r=exc
            stdout=r.stdout or '';stderr=r.stderr or '';rows=read_csv(stdout)
            complete=r.returncode==0
            prefixes=validate_trace(week,rows,stderr) if complete else []
            states,applied=parse(week,mode,stderr,rows,complete)
            if mode==0:
                assert complete;control=states;control_rows=rows;control_prefixes=prefixes
                baseline_rows.extend(rows);baseline_prefixes.extend(prefixes)
                continue
            counts,first,addresses=compare(control,states,mode)
            assert len(rows)<=len(control_rows)
            for a,b in zip(control_rows,rows):
                assert all(a[k]==b[k] for k in ('week','identity','fixture','frame','steps','ref_pc','input','reference_x','reference_y'))
            if complete:
                assert len(states)==len(control) and len(rows)==len(control_rows)
                for a,b in zip(control_rows,rows,strict=True):
                    assert all(a[k]==b[k] for k in a if k not in ('wram_raw','player_oam_scratch'))
                for a,b in zip(control_prefixes,prefixes,strict=True):
                    assert all(a[k]==b[k] for k in a if k not in ('wram_raw','player_oam_scratch'))
            influence=any(counts.get(k+'_boundaries',0) for k in ('compared',*REGIONS))
            if not complete:assert influence,('comparison exit without independently observed difference',label)
            result='INFLUENCE' if influence else 'NO_COMPARED_INFLUENCE'
            summary=dict(week=week,mode=name,result=result,complete=complete,injections=len(applied),bytes_flipped=sum(int(a['count']) for a in applied),counts=counts,first=first)
            summaries.append(summary);all_addresses.extend(dict(week=week,mode=name,**a) for a in addresses)
            report['perturbation_results']=summaries;save_report()
            print(label,result,counts,flush=True)
    write_rows(out/'perturbation-control-frames.csv',baseline_rows);write_rows(out/'perturbation-control-prefixes.csv',baseline_prefixes)
    if all_addresses:write_rows(out/'perturbation-addresses.csv',all_addresses)
    return summaries
