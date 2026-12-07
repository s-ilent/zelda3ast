"""Private controller recordings for the original chained logical-frame fixture."""
import csv
import hashlib
import io
import json
import os
import re
import subprocess
from lifetime_audit import STAGES, replace_once
from perturbation_audit import FIELDS, REGIONS, REF_REGIONS, PREFIX_KEYS, validate_trace
from verification_integrity import read_csv

VERSION = 1
FIXTURE = 'original-room-exit-properties-v1'
INPUT_RE = re.compile(r'([1-4]),([1-7]),([1-9][0-9]*),([0-9a-f]{4})\n')
STAGE_ORDER = {s:i for i,s in enumerate(('initial',*STAGES))}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def instrument(text):
    for old,new in (
        ('#undef main','#undef main\n#include "replay_watch.h"'),
        ('assert(argc==5);','assert(argc==5); replay_init();'),
        ('    uint16 reversed=0,bits=input;', '    if(frame==1) perturb_snapshot(sn,week,id,0,"initial",minsp,route!=kAstWorldLoad_Overworld);\n    input=replay_input(week,id,frame,input);\n    uint16 reversed=0,bits=input;'),
        ('    ZeldaRunFrameInternal(input,1);','    ZeldaRunFrameInternal(input,1);\n    perturb_snapshot(sn,week,id,frame,"frame",minsp,route!=kAstWorldLoad_Overworld);'),
        ('  snes_free(sn);return 0;','  replay_finish();snes_free(sn);return 0;'),
    ):
        text=replace_once(text,old,new)
    for call,stage in zip(('ExitPrefix','GraphicsPrefix','PalettePrefix','ActorPrefix','FinalizeProperties'),tuple(STAGES)[1:],strict=True):
        old=f'ZeldaAstOverworld{call}();'
        text=replace_once(text,old,old+f'perturb_snapshot(sn,week,id,perturb_frame,"{stage}",minsp,true);')
    return text


def prepare(target,here):
    source=here/'original_overworld_properties_probe.c'
    target.write_text(instrument(source.read_text()))
    return {p.name:digest(p.read_bytes()) for p in (source,target,here/'replay_watch.h',here/'perturbation_watch.h')}


def key(r):
    return int(r['identity']),int(r['frame']),STAGE_ORDER[r['stage']]


def input_text(rows):
    return ''.join(f"{r['week']},{r['identity']},{r['frame']},{r['input']}\n" for r in rows)


def parse_inputs(text,week):
    rows=[];ids=[];last=0
    for line in text.splitlines(keepends=True):
        m=INPUT_RE.fullmatch(line)
        if not m:raise ValueError('invalid controller input record')
        w,i,f,v=m.groups();w,i,f,v=int(w),int(i),int(f),int(v,16)
        if w!=week or f>1500:raise ValueError('invalid episode/frame')
        if not ids or ids[-1]!=i:ids.append(i);last=0
        if f!=last+1:raise ValueError('nonconsecutive input frames')
        last=f;rows.append((w,i,f,v))
    if ids!=list(range(1,8)):raise ValueError('incorrect input fixture order')
    return rows


def parse_states(stderr,week,rows,complete):
    states=[dict(zip(FIELDS,line.split(',')[1:],strict=True)) for line in stderr.splitlines() if line.startswith('PERT_STATE,')]
    if complete:
        last={int(r['identity']):int(r['frame']) for r in rows};expected=[]
        for i in range(1,8):
            expected.append((i,0,0))
            expected.extend((i,f,1) for f in range(1,last[i]+1))
            expected.extend((i,last[i],STAGE_ORDER[s]) for s in tuple(STAGES)[1:])
        assert list(map(key,states))==expected,'checkpoint sequence incomplete'
    assert list(map(key,states))==sorted(set(map(key,states))), 'duplicate/unordered checkpoint'
    for r in states:
        assert r['week']==str(week) and r['dungeon'] in ('0','1') and 0<=int(r['minsp'],16)<=511
        assert re.fullmatch('[0-9a-f]{6}',r['pc']) and (r['stage']=='initial' or r['pc']==STAGES[r['stage']])
        assert re.fullmatch('[0-9a-f]{1024}',r['low'])
        assert all(re.fullmatch('[0-9a-f]{16}',r[k]) for k in (*REGIONS,*REF_REGIONS))
    return states


def first_difference(expected,actual):
    def boundary(r):return {k:r[k] for k in ('week','identity','frame','stage','pc')}
    for index,(a,b) in enumerate(zip(expected,actual)):
        if a==b:continue
        result=dict(index=index+1,expected_boundary=boundary(a),actual_boundary=boundary(b))
        result['fields']={k:{'expected':a[k],'actual':b[k]} for k in a if k!='low' and a[k]!=b[k]}
        if a['low']!=b['low']:
            diffs=[dict(offset=f'{i:04x}',expected=f'{x:02x}',actual=f'{y:02x}') for i,(x,y) in enumerate(zip(bytes.fromhex(a['low']),bytes.fromhex(b['low']),strict=True)) if x!=y]
            result.update(low_wram_count=len(diffs),first_low_wram=diffs[0])
        return result
    if len(expected)!=len(actual):
        index=min(len(expected),len(actual))
        return dict(index=index+1,expected_boundary=boundary(expected[index]) if index<len(expected) else None,actual_boundary=boundary(actual[index]) if index<len(actual) else None,reason='missing/extra checkpoint')
    return None


def first_row_difference(expected,actual):
    for i,(a,b) in enumerate(zip(expected,actual)):
        if a!=b:
            return dict(row=i+1,identity=a.get('identity'),frame=a.get('frame'),fields={k:{'expected':a.get(k),'actual':b.get(k)} for k in sorted(set(a)|set(b)) if a.get(k)!=b.get(k)})
    if len(expected)!=len(actual):
        return dict(row=min(len(expected),len(actual))+1,reason='missing/extra row',expected_count=len(expected),actual_count=len(actual))
    return None


def csv_text(rows):
    assert rows
    f=io.StringIO(newline='');w=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator='\n');w.writeheader();w.writerows(rows)
    return f.getvalue()


def check_file(root,entry,name):
    data=(root/name).read_bytes()
    if entry.get(name)!=digest(data):raise ValueError('recording hash mismatch: '+name)
    return data.decode('utf-8')


def load_recording(root,provenance):
    manifest=json.loads((root/'manifest.json').read_text())
    if manifest.get('version')!=VERSION or manifest.get('fixture')!=FIXTURE:raise ValueError('unsupported recording format/fixture')
    for k in ('fixture_files','roms','assets_sha256'):
        if manifest.get(k)!=provenance[k]:raise ValueError('recording provenance mismatch: '+k)
    if set(manifest['weeks'])!={'1','2','3','4'}:raise ValueError('recording episode set mismatch')
    recordings={}
    for week in range(1,5):
        entry=manifest['weeks'][str(week)]
        inputs=check_file(root,entry,f'w{week}-inputs.csv');parse_inputs(inputs,week)
        frames=read_csv(check_file(root,entry,f'w{week}-frames.csv'))
        if inputs!=input_text(frames):raise ValueError('input/trace mismatch')
        states=read_csv(check_file(root,entry,f'w{week}-checkpoints.csv'))
        if any(set(r)!=set(FIELDS) for r in states):raise ValueError('invalid checkpoint schema')
        states=parse_states('\n'.join('PERT_STATE,'+','.join(r[k] for k in FIELDS) for r in states),week,frames,True)
        prefixes=read_csv(check_file(root,entry,f'w{week}-prefixes.csv'))
        validate_trace(week,frames,'\n'.join('OW_FINAL,'+','.join(r[k] for k in PREFIX_KEYS) for r in prefixes))
        recordings[week]=(inputs,frames,states,prefixes)
    return manifest,recordings


def execute(exe,t,assets,out,report,capture,save_report,here,replay_from=None):
    provenance=dict(fixture_files={n:digest((here/n).read_bytes()) for n in ('original_overworld_properties_probe.c','compare_probe.c','replay_watch.h','perturbation_watch.h')},roms=report['validated_rom_sha256'],assets_sha256=digest(assets.read_bytes()),source_files_sha256=report['source_files_sha256'])
    manifest=dict(version=VERSION,fixture=FIXTURE,**provenance,weeks={})
    recordings={};results=[];root=out/'recording'
    if replay_from:
        manifest,recordings=load_recording(replay_from,provenance)
        report['replay_recorded_source_sha256']=manifest['source_files_sha256'];save_report()
    else:root.mkdir()
    def invoke(week,label,inputs=None):
        env=dict(os.environ);env.pop('AST_REPLAY_INPUT',None)
        if inputs is not None:
            p=t/f'replay-w{week}.csv';p.write_text(inputs);env['AST_REPLAY_INPUT']=str(p)
        cmd=[str(exe),str(t/f'original{week}.bs'),str(assets),str(week),str(t/f'supplement{week}.sfc')]
        try:r=capture(label,cmd,capture_output=True,text=True,timeout=480,env=env)
        except subprocess.CalledProcessError as exc:r=exc
        rows=read_csv(r.stdout) if r.stdout else []
        states=parse_states(r.stderr,week,rows,r.returncode==0)
        prefixes=[dict(zip(PREFIX_KEYS,line.split(',')[1:],strict=True)) for line in r.stderr.splitlines() if line.startswith('OW_FINAL,')]
        return r.returncode,rows,states,prefixes
    for week in range(1,5):
        if not replay_from:
            code,frames,states,prefixes=invoke(week,f'record-w{week}')
            assert code==0,('record failed',week,code)
            validate_trace(week,frames,'\n'.join('OW_FINAL,'+','.join(r[k] for k in PREFIX_KEYS) for r in prefixes))
            inputs=input_text(frames);parse_inputs(inputs,week)
            recordings[week]=(inputs,frames,states,prefixes)
            files={f'w{week}-inputs.csv':inputs,f'w{week}-frames.csv':csv_text(frames),f'w{week}-checkpoints.csv':csv_text(states),f'w{week}-prefixes.csv':csv_text(prefixes)}
            manifest['weeks'][str(week)]={}
            for name,content in files.items():
                data=content.encode();(root/name).write_bytes(data);manifest['weeks'][str(week)][name]=digest(data)
        inputs,frames,states,prefixes=recordings[week]
        code,actual_frames,actual_states,actual_prefixes=invoke(week,f'replay-w{week}',inputs)
        diff=first_difference(states,actual_states)
        match=code==0 and diff is None and frames==actual_frames and prefixes==actual_prefixes
        result=dict(week=week,status='PASS' if match else 'FAIL',returncode=code,inputs=len(frames),checkpoints=len(actual_states),first_checkpoint_difference=diff,frame_trace_equal=frames==actual_frames,prefix_trace_equal=prefixes==actual_prefixes,first_frame_trace_difference=first_row_difference(frames,actual_frames),first_prefix_trace_difference=first_row_difference(prefixes,actual_prefixes))
        if match:
            validate_trace(week,actual_frames,'\n'.join('OW_FINAL,'+','.join(r[k] for k in PREFIX_KEYS) for r in actual_prefixes))
        results.append(result);report['replay_results']=results;save_report()
        print('controller replay',week,result['status'],len(actual_states),'checkpoints',flush=True)
        if not match:break
    if not replay_from and len(results)==4 and all(r['status']=='PASS' for r in results):(root/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    return results
