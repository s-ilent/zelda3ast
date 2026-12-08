#!/usr/bin/env python3
"""AST83 focused differential verification of the current checkout.
No source ROMs or generated assets are included in this checkpoint.
"""
import argparse, csv, hashlib, os, shutil, subprocess, sys, tempfile, time, zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from probe_registry import REGISTRY, validate, PREFIX_MARKERS, validate_prefix
from reference_control import execute as execute_reference
from lifetime_audit import prepare as prepare_lifetime, parse as parse_lifetime, summarize as summarize_lifetime, validate_discard_code
from perturbation_audit import prepare as prepare_perturbation, execute as execute_perturbation
from restored_controls import execute as execute_restored
from restored_matching import execute as execute_restored_matching
from controller_replay import prepare as prepare_replay, execute as execute_replay
from replay_scenarios import SCENARIOS, ROOM_EXIT
from matching_control import instrument as instrument_matching, prepare_legacy_probe, install_recordings, execute as execute_matching
from data_audit import AUDITS, BY_NAME as AUDIT_NAMES, execute as execute_audits
from verification_integrity import read_csv, validate_exit_identities, validate_room_identities, validate_prefix_identities, failure_summary
from pristine_control import export_upstream, install_headless_loader, extract_assets, first_trace_difference
here=Path(__file__).resolve().parent
if not __debug__:
    raise SystemExit('Verification requires Python assertions; do not use -O.')
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('corpus',type=Path,nargs='?')
parser.add_argument('results',type=Path,nargs='?')
parser.add_argument('--suite',choices=('full','base','A','B','C','D','historical','historical-A','historical-B','historical-C','historical-D','probes','reference','restored-controls','lifetime','perturbation','replay','audits','matching','restored-matching','restored-presentation','restored-title-pages'),default='full')
parser.add_argument('--jobs',type=int,default=2,help='parallel engine compiler jobs (default: 2)')
parser.add_argument('--pristine-upstream',type=Path,help='Git checkout containing the pinned upstream commit; rebuild independent ALTTP controls')
parser.add_argument('--chapter',action='append',type=int,choices=range(1,14),help='select upstream reference chapter(s); matching suite')
parser.add_argument('--matching-frames',type=int,default=600,help='frames per chapter (0 = complete playthrough)')
parser.add_argument('--replay-from',type=Path,help='private controller recording directory; requires replay suite')
parser.add_argument('--scenario',choices=sorted(SCENARIOS),help='controller replay scenario (default: room-exit)')
parser.add_argument('--list-scenarios',action='store_true')
parser.add_argument('--list-probes',action='store_true')
parser.add_argument('--list-audits',action='store_true')
parser.add_argument('--audit',action='append',choices=sorted(AUDIT_NAMES),help='select historical data audit(s); requires audits suite')
parser.add_argument('--probe',action='append',choices=sorted(REGISTRY))
args=parser.parse_args()
if args.list_audits:
    for audit in AUDITS:print(audit.name, 'tables:',len(audit.outputs),'rows:',sum(o.rows for o in audit.outputs))
    sys.exit(0)
if args.list_scenarios:
    for scenario in SCENARIOS.values():print(scenario.name,scenario.fixture,'episodes:',','.join(map(str,scenario.weeks)),'fixtures:',sum(len(scenario.cases(w)) for w in scenario.weeks),'probe:',scenario.probe)
    sys.exit(0)
if args.list_probes:
    for p in REGISTRY.values():print(p.name,p.track,'US/W1-W4:',p.us,*p.counts,'regions:',','.join(p.fields),'PC:',','.join(p.pcs) or 'see source')
    print('reference_probe: --suite reference --pristine-upstream <pinned upstream checkout> (US + four restored ROMs)')
    sys.exit(0)
if args.corpus is None or args.results is None:parser.error('corpus and results required')
if (args.suite=='probes') != bool(args.probe):parser.error('--probe requires --suite probes and vice versa')
if args.probe and len(set(args.probe))!=len(args.probe):parser.error('duplicate --probe')
if args.audit and args.suite!='audits':parser.error('--audit requires audits suite')
if args.audit and len(set(args.audit))!=len(args.audit):parser.error('duplicate --audit')
if args.pristine_upstream and args.suite not in ('full','base','reference','matching'):parser.error('--pristine-upstream requires full, base, reference or matching')
if args.suite in ('reference','matching') and not args.pristine_upstream:parser.error('reference/matching suite requires --pristine-upstream')
if (args.chapter or args.matching_frames!=600) and args.suite!='matching':parser.error('matching selection requires matching suite')
if args.matching_frames<0 or (args.chapter and len(set(args.chapter))!=len(args.chapter)):parser.error('invalid matching selection')
if args.scenario and args.suite!='replay':parser.error('--scenario requires replay suite')
scenario=SCENARIOS[args.scenario] if args.scenario else ROOM_EXIT
if args.replay_from and args.suite!='replay':parser.error('--replay-from requires replay suite')
if args.jobs<1:parser.error('--jobs must be positive')
corpus=args.corpus.resolve(); out=args.results.resolve();out.mkdir(parents=True,exist_ok=True)
# Selected suites are diagnostic only; full remains the mandatory merge gate.
# probe, expected rows per week, supplementary image required, compared fields
historical={'A':'original_world_route_probe','B':'original_movement_probe','C':'original_live_hud_probe','D':'original_logical_frame_probe'}
if args.suite in historical:registered=[REGISTRY[historical[args.suite]]]
elif args.suite=='probes':registered=[REGISTRY[n] for n in args.probe]
elif args.suite.startswith('historical'):registered=[p for p in REGISTRY.values() if args.suite=='historical' or p.track==args.suite[-1]]
else:registered=[]

if any(out.iterdir()):
    raise SystemExit('Use a fresh results directory for each run.')
source=here.parents[1]
if out.is_relative_to(source):
    raise SystemExit('Private results must be outside the source checkout.')
import json
hashes=json.loads((here/'input-hashes.json').read_text())
def sha(b):return hashlib.sha256(b).hexdigest()
report=dict(suite=args.suite,mandatory_gate=args.suite=='full',status='RUNNING',cases=[])
started=time.monotonic()
def save_report():
    report['elapsed_seconds']=round(time.monotonic()-started,3)
    (out/'verification-report.json').write_text(json.dumps(report,indent=2)+'\n')
save_report()
original_excepthook=sys.excepthook
def record_failure(kind,value,tb):
    report['status']='FAIL';report['error_type']=kind.__name__;report['error']=str(value);save_report()
    original_excepthook(kind,value,tb)
sys.excepthook=record_failure
def run(args,**kw):return subprocess.run(args,check=True,**kw)
def capture(label,command,**kw):
    before=time.monotonic()
    # Keep private raw output even if the probe fails or times out.
    try:
        r=subprocess.run(command,check=False,**kw)
    except subprocess.TimeoutExpired as e:
        (out/(label+'.stdout')).write_bytes(e.stdout or b'')
        (out/(label+'.stderr')).write_bytes(e.stderr or b'')
        report['cases'].append(dict(test=label,status='TIMEOUT',seconds=round(time.monotonic()-before,3),diagnostics=failure_summary(e.stdout,e.stderr)))
        save_report()
        raise
    for suffix,data in (('stdout',r.stdout),('stderr',r.stderr)):
        if data is not None:
            (out/(label+'.'+suffix)).write_bytes(data.encode() if isinstance(data,str) else data)
    report['cases'].append(dict(test=label,status='EXECUTED' if r.returncode==0 else 'FAILED',returncode=r.returncode,seconds=round(time.monotonic()-before,3)))
    if r.returncode:
        report['cases'][-1]['diagnostics']=failure_summary(r.stdout,r.stderr)
    save_report()
    if r.returncode:
        print('Probe failed:',label,'see private stdout/stderr in results',flush=True)
        if r.stdout and isinstance(r.stdout,str):print('Last emitted row:',r.stdout.splitlines()[-1],flush=True)
        r.check_returncode()
    return r
def require_rows(rows,count,fields,label):
    for index,row in enumerate(rows):
        bad={k:row.get(k) for k in fields if row.get(k)!='0'}
        assert not bad,(label,'first divergence',index+1,bad,row)
    assert len(rows)==count,(label,'row count',len(rows),count)
def write_rows(path,rows):
    assert rows
    with path.open('w',newline='') as f:
        wr=csv.DictWriter(f,fieldnames=list(rows[0]));wr.writeheader();wr.writerows(rows)
with tempfile.TemporaryDirectory() as tmp:
    t=Path(tmp)
    if args.suite=='audits':
        report['source_head']=subprocess.check_output(['git','rev-parse','HEAD'],cwd=source,text=True).strip()
        report['test_files_sha256']={p.name:sha(p.read_bytes()) for p in sorted(here.iterdir()) if p.is_file() and p.suffix in ('.py','.json')}
        report['counts']=execute_audits(here,corpus,out,t,hashes,[AUDIT_NAMES[n] for n in args.audit] if args.audit else AUDITS,report,capture,save_report)
        report['status']='PASS';save_report()
        print('data audits PASS',report['counts'],flush=True)
        sys.exit(0)
    # Use the live checkout (including edits to tracked files), not a historical patch stack.
    src=t/'zelda3';src.mkdir()
    tracked=subprocess.check_output(['git','ls-files','-z'],cwd=source).decode().split('\0')
    for name in tracked:
        if not name.startswith(('src/','snes/','third_party/','assets/','other/')):continue
        p=source/name
        if not p.is_file():continue
        target=src/name;target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(p,target)
    report['source_head']=subprocess.check_output(['git','rev-parse','HEAD'],cwd=source,text=True).strip()
    report['source_files_sha256']=sha('\n'.join(f'{p.relative_to(src).as_posix()}:{sha(p.read_bytes())}' for p in sorted(src.rglob('*')) if p.is_file()).encode())
    report['test_files_sha256']={p.name:sha(p.read_bytes()) for p in sorted(here.iterdir()) if p.is_file() and p.suffix in ('.py','.c','.h','.json','.csv')}
    report['expected_rom_sha256']=hashes
    report['validated_rom_sha256']={}
    report['compiler']=subprocess.check_output(['cc','--version'],text=True).splitlines()[0]
    report['jobs']=args.jobs
    save_report()
    print('verification source:',report['source_head'],flush=True)
    inc=t/'include';inc.mkdir();(inc/'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
    with zipfile.ZipFile(corpus/'AST-PC-Corpus.zip') as z:
        us=z.read(next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc')))
        assert sha(us)==hashes['us'];report['validated_rom_sha256']['us']=sha(us);(src/'zelda3.sfc').write_bytes(us)
        for w in (range(1,5) if args.suite not in ('base','reference','restored-controls','matching','restored-matching','restored-presentation','restored-title-pages') else ()):
            orig=z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs')))
            supp=z.read(next(n for n in z.namelist() if f'(Week {w})' in n and n.endswith('.sfc')))
            assert sha(orig)==hashes[f'original_w{w}'] and sha(supp)==hashes[f'supplement_w{w}']
            report['validated_rom_sha256'].update({f'original_w{w}':sha(orig),f'supplement_w{w}':sha(supp)})
            (t/f'original{w}.bs').write_bytes(orig);(t/f'supplement{w}.sfc').write_bytes(supp)
    save_report()
    if args.suite=='reference':
        checks=execute_reference(src,t,here,corpus,args.pristine_upstream.resolve(),hashes,report,run,capture,save_report)
        write_rows(out/'reference-summary.csv',checks)
        report['counts']=dict(reference_comparison_steps=sum(c['steps'] for c in checks),reference_checks=len(checks))
        report['status']='PASS';save_report()
        print('reference suite PASS',report['counts'],flush=True)
        sys.exit(0)
    run([sys.executable,'assets/restool.py','--extract-from-rom'],cwd=src,stdout=subprocess.DEVNULL)
    assets=src/'zelda3_assets.dat'
    common=['cc','-O1','-ffunction-sections','-fdata-sections','-I.','-iquote','src','-I'+str(inc),'-DAST57_SCRATCH_AUDIT']
    def build_objects(root, objdir, flags):
        objdir.mkdir()
        units=[str(p.relative_to(root)) for p in sorted((root/'src').glob('*.c')) if p.name not in ('main.c','config.c','glsl_shader.c','opengl.c')]+[str(p.relative_to(root)) for p in sorted((root/'snes').glob('*.c'))]+['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
        def compile_unit(pair):
            i,unit=pair
            obj=objdir/f'unit{i}.o';run(flags+['-c',unit,'-o',str(obj)],cwd=root);return str(obj)
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            return list(pool.map(compile_unit,enumerate(units)))
    lifetime_probe=t/'lifetime_probe.c'
    if args.suite=='lifetime':
        report['lifetime_instrumentation']=prepare_lifetime(src,lifetime_probe,here)
        save_report()
    perturbation_probe=t/'perturbation_probe.c'
    if args.suite=='perturbation':
        report['perturbation_instrumentation']=prepare_perturbation(perturbation_probe,here);save_report()
    replay_probe=t/'replay_probe.c'
    if args.suite=='replay':
        report['replay_instrumentation']=prepare_replay(replay_probe,here,scenario);save_report()
    legacy_probe=here/'compare_probe.c'
    if args.suite in ('full','base','matching'):
        report['matching_instrumentation']={'candidate':instrument_matching(src)}
        if args.suite in ('full','base'):
            legacy_probe=t/'strict_compare_probe.c'
            report['matching_instrumentation']['legacy_probe']=prepare_legacy_probe(here,legacy_probe)
        save_report()
    objs=build_objects(src,t/'candidate-objects',common)
    if args.pristine_upstream:
        base=t/'pristine'
        report['pristine_upstream']=export_upstream(args.pristine_upstream.resolve(),base)
        report['pristine_upstream']['loader_shim_sha256']=install_headless_loader(base)
        base_assets=extract_assets(base,us)
        report['pristine_upstream']['asset_pack_sha256']=sha(base_assets.read_bytes())
        report['pristine_upstream']['candidate_asset_pack_sha256']=sha(assets.read_bytes())
        flags=[f for f in common if f!='-DAST57_SCRATCH_AUDIT']
        if args.suite in ('full','base','matching'):
            report['matching_instrumentation']['upstream']=instrument_matching(base)
        base_objs=build_objects(base,t/'pristine-objects',flags)
        run(flags+['-DBASELINE',str(legacy_probe)]+base_objs+['-Wl,--gc-sections','-lm','-o',str(t/'pristine_compare_probe')],cwd=base)
        save_report()
    if args.suite=='matching':
        chapters=install_recordings(args.pristine_upstream.resolve(),(src,base))
        report['matching_recordings']=chapters
        for root,objects,opts,name in ((src,objs,common,'matching-candidate'),(base,base_objs,flags+['-DBASELINE'],'matching-upstream')):
            run(opts+[str(here/'matching_probe.c')]+objects+['-Wl,--gc-sections','-lm','-o',str(t/name)],cwd=root)
        results=execute_matching(t/'matching-candidate',t/'matching-upstream',src,base,assets,base_assets,chapters,args.matching_frames,args.chapter or list(range(1,14)),report,capture,save_report)
        report['counts']=dict(chapters=len(results),matched_frames=sum(r['frames'] for r in results),complete_chapters=sum(r['complete'] for r in results))
        report['status']='PASS';save_report();sys.exit(0)
    names={'full':('original_overworld_properties_probe','original_overworld_exit_probe','original_overworld_map_probe','original_overworld_collision_probe','original_overworld_scroll_probe','original_overworld_loading_reconcile_probe','original_overworld_transition_probe','original_overworld_scroll_transition_probe','compare_probe'),
           'base':('original_overworld_exit_probe','original_overworld_collision_probe','compare_probe'),
           'restored-controls':('compare_probe',),
           'restored-matching':('restored_matching_probe',),
           'restored-presentation':('restored_presentation_probe',),
           'restored-title-pages':('restored_title_pages_probe',),
           'lifetime':('original_overworld_properties_probe',),
           'perturbation':('original_overworld_properties_probe',),
           'replay':(scenario.probe,)}
    selected=names[args.suite] if args.suite in names else tuple(p.name for p in registered)
    for name in selected:
        run(common+(['-I'+str(here),str(lifetime_probe)] if args.suite=='lifetime' else ['-I'+str(here),str(perturbation_probe)] if args.suite=='perturbation' else ['-I'+str(here),str(replay_probe)] if args.suite=='replay' else [str(legacy_probe if name=='compare_probe' else here/(name+'.c'))])+objs+['-Wl,--gc-sections','-lm']+(list(scenario.link_flags) if args.suite=='replay' else REGISTRY[name].link_flags if name in REGISTRY else ['-Wl,--wrap=cart_read,--wrap=cart_write'] if name in ('original_overworld_properties_probe','original_overworld_exit_probe','original_overworld_loading_reconcile_probe') else ['-Wl,--wrap=zelda_apu_write'] if name=='restored_presentation_probe' else ['-Wl,--wrap=cpu_runOpcode'] if name=='restored_title_pages_probe' else [])+['-o',str(t/name)],cwd=src)
    print('compiled',len(selected),'selected probes',flush=True)
    report['build_and_setup_seconds']=round(time.monotonic()-started,3)
    save_report()
    if args.suite=='restored-title-pages':
        from restored_title_pages import execute as execute_title_pages
        report['counts']=execute_title_pages(t/'restored_title_pages_probe',t,assets,corpus,hashes,report,capture,save_report,out)
        report['status']='PASS';save_report();sys.exit(0)
    if args.suite=='restored-presentation':
        from restored_presentation import execute as execute_presentation
        report['counts']=execute_presentation(t/'restored_presentation_probe',t,assets,corpus,hashes,report,capture,save_report,out)
        report['status']='PASS';save_report();sys.exit(0)
    if args.suite=='replay':
        results=execute_replay(t/scenario.probe,t,assets,out,report,capture,save_report,here,args.replay_from.resolve() if args.replay_from else None,scenario)
        passed=len(results)==len(scenario.weeks) and all(r['status']=='PASS' for r in results)
        report['counts']=dict(episodes=len(results),inputs=sum(r['inputs'] for r in results),checkpoints=sum(r['checkpoints'] for r in results))
        report['status']='PASS' if passed else 'FAIL';save_report();sys.exit(0 if passed else 1)
    if args.suite=='perturbation':
        results=execute_perturbation(t/'original_overworld_properties_probe',t,assets,out,report,capture,save_report,write_rows)
        report['counts']=dict(variants=len(results),influence_cases=sum(r['result']=='INFLUENCE' for r in results),snapshots=sum(r['counts']['snapshots'] for r in results),injections=sum(r['injections'] for r in results))
        report['status']='FAIL' if report['counts']['influence_cases'] else 'PASS';save_report();sys.exit(1 if report['status']=='FAIL' else 0)
    if args.suite=='lifetime':
        life=[];hud=[];frame_rows=[];boundaries=[];discards=[];prefix_rows=[]
        for w in range(1,5):
            label=f'lifetime-w{w}'
            validate_discard_code((t/f'original{w}.bs').read_bytes())
            r=capture(label,[str(t/'original_overworld_properties_probe'),str(t/f'original{w}.bs'),str(assets),str(w),str(t/f'supplement{w}.sfc')],capture_output=True,text=True,timeout=480)
            rows=read_csv(r.stdout)
            require_rows(rows,{1:4683,2:3920,3:3605,4:1515}[w],('wram_outside_scratch','sram','vram','cgram','oam'),label)
            validate_room_identities(rows,w)
            assert all(x['native_x']==x['reference_x'] and x['native_y']==x['reference_y'] and x['ref_pc']=='808088' for x in rows)
            prefix_keys='week identity steps wram_raw wram_outside_scratch player_oam_scratch sram vram cgram oam screen x y scroll_x scroll_y'.split()
            pr=[dict(zip(prefix_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_FINAL,')]
            validate_prefix_identities(pr,w)
            require_rows(pr,7,('wram_outside_scratch','sram','vram','cgram','oam'),label)
            for identity in range(1,8):
                rr=[x for x in rows if int(x['identity'])==identity]
                assert rr[-1]['module']=='4' and rr[-1]['submodule']=='0' and sum(x['module']=='11' for x in rr)==18
            a,b,c,d=parse_lifetime(w,rows,r.stderr);life.extend(a);hud.extend(b);boundaries.extend(c);discards.extend(d);frame_rows.extend(rows);prefix_rows.extend(pr)
            print(label,len(a),'mismatch observations',len(b),'HUD returns',flush=True)
        write_rows(out/'lifetime-observations.csv',life)
        write_rows(out/'lifetime-frame-comparison.csv',frame_rows)
        write_rows(out/'lifetime-prefix-comparison.csv',prefix_rows)
        write_rows(out/'lifetime-boundaries.csv',boundaries)
        if discards:write_rows(out/'lifetime-discarded-reads.csv',discards)
        if hud:write_rows(out/'lifetime-hud-returns.csv',hud)
        address,stage,hud_summary=summarize_lifetime(life,hud)
        write_rows(out/'lifetime-by-address.csv',address)
        write_rows(out/'lifetime-by-stage.csv',stage)
        if hud_summary:write_rows(out/'lifetime-hud-summary.csv',hud_summary)
        report['counts']=dict(frames=len(frame_rows),mismatch_observations=len(life),hud_returns=len(hud),boundary_snapshots=len(boundaries),discarded_high_byte_reads=len(discards),after_discard_access={a:sum(r['access']==a for r in discards) for a in 'RWU'})
        report['lifetime_by_stage']=stage;report['hud_by_caller']=hud_summary
        report['status']='PASS';save_report();sys.exit(0)
    if args.suite=='restored-matching':
        rows=execute_restored_matching(t/'restored_matching_probe',t,assets,corpus,hashes,report,capture,save_report,out)
        write_rows(out/'restored-matching-summary.csv',rows)
        report['counts']=dict(fixtures=len(rows),matched_frames=sum(r['matched_frames'] for r in rows),negative_controls=2*len(rows),input_replay_frames=sum(r['input_replay_frames'] for r in rows))
        report['status']='PASS';save_report();sys.exit(0)
    if args.suite=='restored-controls':
        checks,rows=execute_restored(t/'compare_probe',t,assets,corpus,hashes,report,capture,save_report)
        write_rows(out/'restored-control-summary.csv',checks)
        write_rows(out/'restored-control-comparison.csv',rows)
        report['counts']=dict(recipes=len(checks),rows=len(rows),negative_controls=sum(c['negative_control'] for c in checks))
        report['status']='PASS';save_report()
        print('restored controls PASS',report['counts'],flush=True);sys.exit(0)
    if registered:
        env=dict(os.environ)
        for key in ('AST_ROOM_START','AST67_TRACE'):env.pop(key,None)
        failures=[];total=0;passed=0;prefix_total=0
        for p in registered:
            all_rows=[];prefix_rows=[]
            for w,count in enumerate((p.us,*p.counts)):
                if count<0:continue
                label=f'{p.name}-w{w}'
                rom=t/f'original{w}.bs' if w else src/'zelda3.sfc'
                cmd=[str(t/p.name),str(rom)]
                if p.restored:
                    with zipfile.ZipFile(corpus/f'ast{w}.zip') as z:
                        data=z.read(next(n for n in z.namelist() if n.endswith('.smc')));data=data[len(data)%32768:]
                    assert sha(data)==hashes[f'restored_w{w}']
                    report['validated_rom_sha256'][f'restored_w{w}']=sha(data)
                    restored=t/f'restored{w}.sfc';restored.write_bytes(data);cmd.append(str(restored))
                cmd.extend([str(assets),str(w)])
                if p.supplemental:cmd.append(str(t/f'supplement{w}.sfc'))
                try:
                    r=capture(label,cmd,capture_output=True,text=True,timeout=p.timeout,env=env)
                    reader=csv.DictReader(r.stdout.splitlines());rows=list(reader)
                    assert reader.fieldnames and 'week' in reader.fieldnames,(label,'missing header')
                    assert all(None not in row and None not in row.values() for row in rows),(label,'malformed row')
                    validate(p,w,rows)
                    pr=validate_prefix(p,w,r.stderr) if p.name in PREFIX_MARKERS else []
                except (AssertionError,subprocess.SubprocessError,ValueError,KeyError) as exc:
                    failures.append(dict(test=label,error=str(exc)));report['historical_failures']=failures
                    print('FAIL',label,str(exc)[:240],flush=True)
                else:
                    all_rows.extend(rows);prefix_rows.extend(pr);total+=len(rows);passed+=1;prefix_total+=len(pr)
                    report['cases'][-1].update(validation='PASS',rows=len(rows),expected_rows=count,prefix_rows=len(pr))
                save_report()
            if all_rows:write_rows(out/(p.name+'.csv'),all_rows)
            if prefix_rows:write_rows(out/(p.name+'-prefix.csv'),prefix_rows)
            print(p.name,'validated rows',len(all_rows),flush=True)
        report['counts']=dict(historical_rows=total,historical_prefix_rows=prefix_total,historical_cases_passed=passed,historical_cases_failed=len(failures))
        report['status']='FAIL' if failures else 'PASS';save_report()
        print('historical suite',report['status'],total,'rows',passed,'cases passed',len(failures),'failed',flush=True)
        sys.exit(1 if failures else 0)
    rooms=[];routine=[];prefix=[];maps=[];collision=[];scroll=[];load_frames=[];iris_walkout=[];movement=[];movement_positions=[];transitions=[];entrance_lookups=[];scroll_transition=[];transition_frames=[]
    prefix_keys='week identity steps wram_raw wram_outside_scratch player_oam_scratch sram vram cgram oam screen x y scroll_x scroll_y'.split()
    for w in (range(5) if args.suite=='full' else (0,)):
        orig=t/f'original{w}.bs' if w else src/'zelda3.sfc'
        r=capture(f'overworld-exit-w{w}',[str(t/'original_overworld_exit_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=90)
        rows=read_csv(r.stdout);require_rows(rows,248 if w else 304,('wram_outside_stack','vram','cgram','oam'),f'overworld-exit-w{w}');validate_exit_identities(rows,w);routine.extend(rows)
        label=f'overworld-collision-w{w}'
        r=capture(label,[str(t/'original_overworld_collision_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=90)
        cr=read_csv(r.stdout)
        expected_collision={'fine':16384 if w else 15008,'coarse':4096 if w else 3824}
        assert [(x['stage'],int(x['layout'])) for x in cr]==[(k,l) for l in range(2) for k in expected_collision],(label,'fixture sequence')
        assert all(int(x['week'])==w and int(x['cases'])==expected_collision[x['stage']] and int(x['steps'])>0 for x in cr),(label,'case counts')
        collision.extend(cr)
        if not w:continue
        label=f'overworld-scroll-w{w}'
        r=capture(label,[str(t/'original_overworld_scroll_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=120)
        sr=read_csv(r.stdout)
        expected_scroll={'scroll':4608,'scroll_upload':1600,'transition':2304,'transition_upload':2304,'chain_map':392,'chain_scroll':3136,'chain_scroll_upload':1664}
        require_rows(sr,16008,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        assert {stage:sum(x['stage']==stage for x in sr) for stage in expected_scroll}==expected_scroll,(label,'stage counts')
        assert all(int(x['week'])==w for x in sr),(label,'episode')
        assert len({(x['screen'],x['stage'],x['fixture']) for x in sr})==len(sr),(label,'duplicate fixture')
        scroll.extend(sr)
        label=f'overworld-map-w{w}'
        r=capture(label,[str(t/'original_overworld_map_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=180)
        mr=read_csv(r.stdout)
        require_rows(mr,8082,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        expected=[(w,sc,f,stage) for all_ in (0,1) for sc in range(64) if not all_ or (sc<56 and sc%8!=7) for f in (0,1) for stage in (('four','tilemap','upload') if all_ else ('one',))]
        expected += [(w,sc,f,'event') for sc in range(64) for f in range(2)]
        expected += [(w,sc,f,stage) for sc in range(64) if sc<56 and sc%8!=7 for f in range(16) for stage in ('screen','screen_upload')]
        expected += [(w,sc,f,stage) for sc in range(64) for f in range(6) for stage in (('overlay','overlay_upload','chain_screen','chain_upload') if sc<56 and sc%8!=7 else ('overlay','overlay_upload'))]
        expected += [(w,sc,f*18+step,'spotlight') for sc in range(64) for f in range(4) for step in range(18)]
        assert [(int(x['week']),int(x['screen']),int(x['fixture']),x['stage']) for x in mr]==expected,(label,'fixture sequence')
        maps.extend(mr)
        r=capture(f'overworld-properties-w{w}',[str(t/'original_overworld_properties_probe'),str(orig),str(assets),str(w),str(t/f'supplement{w}.sfc')],capture_output=True,text=True,timeout=480)
        rows=read_csv(r.stdout)
        require_rows(rows,{1:4683,2:3920,3:3605,4:1515}[w],('wram_outside_scratch','sram','vram','cgram','oam'),f'overworld-properties-w{w}')
        for x in rows:
            assert x['native_x']==x['reference_x'] and x['native_y']==x['reference_y'] and x['ref_pc']=='808088',('first coordinate/PC divergence',x)
        validate_room_identities(rows,w)
        for identity in range(1,8):
            rr=[x for x in rows if int(x['identity'])==identity]
            assert rr[-1]['module']=='4' and rr[-1]['submodule']=='0' and sum(x['module']=='11' for x in rr)==18
        rooms.extend(rows)
        pr=[dict(zip(prefix_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_FINAL,')];assert len(pr)==7 and all(all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in pr);validate_prefix_identities(pr,w);prefix.extend(pr)
        label=f'overworld-loading-w{w}'
        r=capture(label,[str(t/'original_overworld_loading_reconcile_probe'),str(orig),str(assets),str(w),str(t/f'supplement{w}.sfc')],capture_output=True,text=True,timeout=480)
        prior=read_csv(r.stdout)
        require_rows(prior,{1:4683,2:3920,3:3605,4:1515}[w],('wram_outside_scratch','sram','vram','cgram','oam'),label)
        validate_room_identities(prior,w)
        assert all(x['native_x']==x['reference_x'] and x['native_y']==x['reference_y'] and x['ref_pc']=='808088' for x in prior)
        keys='week identity stage steps wram_raw wram_outside_scratch player_oam_scratch sram vram cgram oam module submodule'.split()
        chain=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
        loaded=[x for x in chain if x['stage'].startswith('frame')]
        walking=[x for x in chain if x['stage'] in ('iris','walkout')]
        moving=[x for x in chain if x['stage']=='movement']
        tf=[x for x in chain if x['stage'] in ('edge','transition')]
        assert len(chain)==len(loaded)+len(walking)+len(moving)+len(tf)
        require_rows(tf,133 if w==1 else 0,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        if w==1:
            assert [(int(x['week']),int(x['identity']),x['stage'],int(x['module']),int(x['submodule'])) for x in tf]==[(1,i,stage,9,n) for i in range(1,8) for stage,n in [('edge',1)]+[('transition',min(6,j+2)) for j in range(18)]]
            assert all(int(x['steps'])>0 for x in tf)
        transition_frames.extend(tf)
        count={1:162,2:124,3:0,4:0}[w]
        require_rows(moving,7*count,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        assert [(int(x['week']),int(x['identity']),int(x['module']),int(x['submodule'])) for x in moving]==[(w,i,9,0) for i in range(1,8) for f in range(count)]
        assert all(int(x['steps'])>0 for x in moving)
        movement.extend(moving)
        mk='week identity frame input applied prev_x prev_y x y prev_scroll_x prev_scroll_y scroll_x scroll_y stripe'.split()
        mp=[dict(zip(mk,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_MOVE,')]
        assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in mp]==[(w,i,f) for i in range(1,8) for f in range(count)]
        assert all(int(x['stripe']) in (0,1) for x in mp)
        for i in range(1,8):
            rr=[x for x in mp if int(x['identity'])==i]
            assert all((a['x'],a['y'],a['scroll_x'],a['scroll_y'])==(b['prev_x'],b['prev_y'],b['prev_scroll_x'],b['prev_scroll_y']) for a,b in zip(rr,rr[1:]))
        movement_positions.extend(mp)
        require_rows(walking,238 if w<=2 else 0,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        if w<=2:
            assert [(int(x['week']),int(x['identity']),x['stage']) for x in walking]==[(w,i,stage) for i in range(1,8) for stage in ['iris']*18+['walkout']*16]
            for i in range(1,8):
                rr=[x for x in walking if int(x['identity'])==i]
                assert [(int(x['module']),int(x['submodule'])) for x in rr[17:]]==[(9,10)]*16+[(9,0)]
                assert all(int(x['module'])==16 and int(x['submodule']) in (0,1) for x in rr[:17])
            assert all(int(x['steps'])>0 for x in walking)
        iris_walkout.extend(walking)
        require_rows(loaded,21,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        assert [(int(x['week']),int(x['identity']),x['stage'],int(x['module']),int(x['submodule'])) for x in loaded]==[(w,i,f'frame{f}',m,n) for i in range(1,8) for f,(m,n) in enumerate(((8,1),(8,2),(16,0)))],(label,'fixture sequence')
        assert all(int(x['steps'])>0 for x in loaded)
        load_frames.extend(loaded)
        label=f'overworld-transition-w{w}'
        r=capture(label,[str(t/'original_overworld_transition_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=180)
        tr=read_csv(r.stdout)
        require_rows(tr,9608,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        assert all(int(x['week'])==w and int(x['steps'])>0 for x in tr)
        expected=[(area,'edge',d*4+f) for area in range(64) for d in range(4) if not ((d==0 and area%8==7) or (d==1 and area%8==0) or (d==2 and area>=56) or (d==3 and area<8)) for f in range(4)]
        expected += [(sc,'special',i*2+f) for i in range(4) for sc in range(65) for f in range(2)]
        expected += [(k,'portal',f) for k in range(16) for f in range(128)]
        expected += [(mode,'rain',f*8+e*4+phase) for mode in range(3) for f in range(256) for e in range(2) for phase in range(4)]
        assert [(int(x['screen']),x['stage'],int(x['fixture'])) for x in tr]==expected
        transitions.extend(tr)
        el=[dict(zip(('week','stage','cases','steps'),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('ENTRANCE,')]
        assert [(int(x['week']),x['stage'],int(x['cases'])) for x in el]==[(w,'tiles',1024),(w,'positions',7569)]
        assert all(int(x['steps'])>0 for x in el)
        entrance_lookups.extend(el)
        label=f'overworld-scroll-transition-w{w}'
        r=capture(label,[str(t/'original_overworld_scroll_transition_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=180)
        st=read_csv(r.stdout)
        expected_scroll_transition={'rebuild':784,'initial':784,'initial_upload':784,'aux':128,'aux_upload0':128,'aux_finish':128,'aux_upload1':128,'map_gfx':98,'map_gfx_upload':98,'reload':768,'camera':14336,'scroll_rebuild':182,'scroll_initial':182,'scroll_initial_upload':182,'scroll_start':182,'scroll_start_upload':91,'scroll_run':5824,'scroll_run_upload':2912,'scroll_ease':1554,'scroll_ease_upload':758,'start':768,'ease':6528,'finalize':980}
        require_rows(st,38307,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        assert {stage:sum(x['stage']==stage for x in st) for stage in expected_scroll_transition}==expected_scroll_transition
        assert len({(x['screen'],x['stage'],x['fixture']) for x in st})==len(st)
        assert all(int(x['week'])==w and int(x['steps'])>0 for x in st)
        scroll_transition.extend(st)
        print('week',w,'frames',len(rows),'outdoor-property cases',len(pr),'loading frames',len(loaded),flush=True)
    write_rows(out/'original-overworld-exit-comparison.csv',routine)
    if args.suite=='full':
        write_rows(out/'original-room-exit-comparison.csv',rooms);write_rows(out/'original-overworld-properties-comparison.csv',prefix)
        write_rows(out/'original-overworld-map-comparison.csv',maps)
        write_rows(out/'original-overworld-scroll-comparison.csv',scroll)
        write_rows(out/'original-overworld-loading-comparison.csv',load_frames)
        write_rows(out/'original-overworld-iris-walkout-comparison.csv',iris_walkout)
        assert sum((x['prev_x'],x['prev_y'])!=(x['x'],x['y']) for x in movement_positions)==1729
        assert sum(int(x['stripe']) for x in movement_positions)==77
        write_rows(out/'original-overworld-movement-comparison.csv',movement)
        write_rows(out/'original-overworld-movement-positions.csv',movement_positions)
        write_rows(out/'original-overworld-transition-comparison.csv',transitions)
        write_rows(out/'original-overworld-entrance-lookups.csv',entrance_lookups)
        write_rows(out/'original-overworld-scroll-transition-comparison.csv',scroll_transition)
        write_rows(out/'original-overworld-screen-transition-frames.csv',transition_frames)
    write_rows(out/'original-overworld-collision-comparison.csv',collision)
    control={r['test']:r['control_sha256'] for r in csv.DictReader((here/'ast81-regression.csv').open())}
    reg=[];env=dict(os.environ);env.pop('AST53_US_COMPARE',None);env.pop('AST61_FIXTURE',None);env.pop('AST53_DETAIL',None)
    def check(name,data):
        h=sha(data);assert h==control[name],(name,h,control[name]);reg.append(dict(test=name,candidate_sha256=h,control_sha256=control[name],result='PASS'))
    for name,n in [('us-native.raw',120),('us-diff.raw',10)]:
        e=dict(env)
        if n==10:e['AST53_US_COMPARE']='1'
        data=capture(name,[str(t/'compare_probe'),str(src/'zelda3.sfc'),str(assets),str(n)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,env=e,timeout=90).stdout
        if args.pristine_upstream:
            raw=capture('pristine-'+name,[str(t/'pristine_compare_probe'),str(base/'zelda3.sfc'),str(base_assets),str(n)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,env=e,timeout=90).stdout
            live=dict(test=name,upstream_sha256=sha(raw),candidate_sha256=sha(data),retained_sha256=control[name])
            diff=first_trace_difference(data,raw)
            live['first_difference']=diff
            live['status']='PASS' if data==raw and sha(raw)==control[name] else 'FAIL'
            report['pristine_upstream'].setdefault('traces',[]).append(live)
            save_report()
            assert data==raw,(name,'pristine trace divergence',diff)
            assert sha(raw)==control[name],(name,'pristine trace differs from retained control',sha(raw),control[name])
        check(name,data)
    for w in (range(1,5) if args.suite=='full' else ()):
        with zipfile.ZipFile(corpus/f'ast{w}.zip') as z:
            b=z.read(next(n for n in z.namelist() if n.endswith('.smc')));b=b[len(b)%32768:]
        assert sha(b)==hashes[f'restored_w{w}'];report['validated_rom_sha256'][f'restored_w{w}']=sha(b);p=t/'restored.sfc';p.write_bytes(b)
        for f in ('cold','carry'):
            e=dict(env)
            if f=='carry':e['AST61_FIXTURE']=f
            data=capture(f'restored-w{w}-{f}',[str(t/'compare_probe'),str(p),str(assets),'post-logo'],capture_output=True,env=e,timeout=90).stdout
            check(f'smoke-{w}-{f}.csv',data)
    write_rows(out/'ast83-regression.csv',reg)
    report['counts']=dict(room_frames=len(rooms),exit_cases=len(routine),property_cases=len(prefix),traces=len(reg),map_cases=len(maps),collision_cases=sum(int(x['cases']) for x in collision),scroll_cases=len(scroll),loading_frames=len(load_frames),iris_frames=sum(x['stage']=='iris' for x in iris_walkout),walkout_frames=sum(x['stage']=='walkout' for x in iris_walkout),movement_frames=len(movement),transition_cases=len(transitions),entrance_lookups=sum(int(x['cases']) for x in entrance_lookups),scroll_transition_cases=len(scroll_transition),screen_transition_frames=sum(x['stage']=='transition' for x in transition_frames),screen_transition_edges=sum(x['stage']=='edge' for x in transition_frames))
    report['status']='PASS';save_report()
    print('selected tests passed',args.suite,len(rooms),len(routine),len(prefix),len(reg),len(maps),flush=True)
