"""AST83 restored-stage recipes; bounded negative controls, not native boot."""
import csv
import hashlib
import os
import zipfile
from verification_integrity import read_csv
from pristine_control import first_trace_difference

STAGES = {'sentinel':1,'frame':1,'boundary':2,'boundary-corrupt':2,
          'post-logo':8,'tilemap-corrupt':7,'save-corrupt':8}
FIXTURES = ('warm','other','mismatch','stale','carry')


def validate(stage, raw):
    rows=read_csv(raw.decode())
    assert len(rows)==STAGES[stage], (stage,'row count',len(rows))
    final=rows[-1]
    negative={'sentinel':'sentinel','boundary-corrupt':'clock-sentinel',
              'tilemap-corrupt':'tilemap-sentinel','save-corrupt':'save-sentinel'}
    if stage in negative:
        assert final['stage']==negative[stage] and final['status']=='1', (stage,'expected pre-mismatch',final)
    if stage=='sentinel':
        for region,offset in zip(('wram','sram','vram','cgram','oam'),('0001db20','000024ff','00000100','00000100','00000100')):
            assert final[region]=='1' and final['first_'+region]==offset, (stage,region,final)
    if stage=='save-corrupt':
        assert final['sram']=='1' and final['first_sram']=='00002416', (stage,final)
    if stage in ('post-logo','tilemap-corrupt','save-corrupt'):
        assert sum(r['stage']=='reference-only-resume' and r['status']=='not-compared' for r in rows)==1, 'reference-only bridge must remain explicitly unverified'
    return rows


def execute(exe, tmp, assets, corpus, hashes, report, capture, save_report):
    env={k:v for k,v in os.environ.items() if k not in ('AST53_US_COMPARE','AST61_FIXTURE','AST53_DETAIL')}
    summaries=[];all_rows=[]
    for w in range(1,5):
        key=f'restored_w{w}'
        with zipfile.ZipFile(corpus/f'ast{w}.zip') as z:
            b=z.read(next(n for n in z.namelist() if n.endswith('.smc')));b=b[len(b)%32768:]
        assert hashlib.sha256(b).hexdigest()==hashes[key], ('ROM hash',key)
        report['validated_rom_sha256'][key]=hashes[key]
        rom=tmp/f'{key}.sfc';rom.write_bytes(b)
        recipes=[(s,None) for s in STAGES]+[('post-logo',f) for f in FIXTURES]
        for stage,fixture in recipes:
            label=f'restored-w{w}-{fixture or stage}'
            e=dict(env)
            if fixture:e['AST61_FIXTURE']=fixture
            cmd=[str(exe),str(rom),str(assets),'1' if stage=='frame' else stage]
            a=capture(label+'-first',cmd,capture_output=True,env=e,timeout=90).stdout
            b=capture(label+'-repeat',cmd,capture_output=True,env=e,timeout=90).stdout
            assert a==b,(label,'first trace divergence',first_trace_difference(a,b))
            rows=validate(stage,a)
            all_rows.extend(dict(week=w,recipe=fixture or stage,**r) for r in rows)
            summaries.append(dict(test=label,rows=len(rows),sha256=hashlib.sha256(a).hexdigest(),negative_control=stage in ('sentinel','boundary-corrupt','tilemap-corrupt','save-corrupt'),status='PASS'))
            report['restored_control_checks']=summaries;save_report()
        print('restored controls week',w,'passed',flush=True)
    return summaries,all_rows
