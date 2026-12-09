"""Shared mandatory full/base comparison contract. No optional suites."""
import csv, hashlib, os, subprocess, zipfile
from verification_integrity import read_csv, validate_exit_identities, validate_room_identities, validate_prefix_identities, OrderedCapture
from pristine_control import first_trace_difference


def sha(b):return hashlib.sha256(b).hexdigest()
def require_rows(rows,count,fields,label):
    for index,row in enumerate(rows):
        bad={k:row.get(k) for k in fields if row.get(k)!='0'}
        assert not bad,(label,'first divergence',index+1,bad,row)
    assert len(rows)==count,(label,'row count',len(rows),count)
# After #86, the original player OAM pointer bytes $74/$75 match at
# every mandatory frame/property boundary. Keep the separate diagnostic
# column, but no longer permit nonzero values at those boundaries.
ROOM_PROPERTY_FIELDS = ('wram_outside_scratch','player_oam_scratch','sram','vram','cgram','oam')

def write_rows(path,rows):
    assert rows
    with path.open('w',newline='') as f:
        wr=csv.DictWriter(f,fieldnames=list(rows[0]));wr.writeheader();wr.writerows(rows)


SWORD_COUNTS = dict(sword_fixtures=84, sword_frames=45201)
SWORD_CASES = {f'starting-room-sword-w{w}-s{s}' for w in range(1,5) for s in range(1,4)}


def sword_specs(t, assets):
    for week in range(1, 5):
        for sword in range(1, 4):
            yield (f'starting-room-sword-w{week}-s{sword}',
                   [str(t/'original_overworld_properties_probe'), str(t/f'original{week}.bs'), str(assets), str(week), str(t/f'supplement{week}.sfc'), str(sword)],
                   dict(capture_output=True, text=True, timeout=480))


def initial_specs(t, src, assets, suite):
    for week in (range(5) if suite == 'full' else (0,)):
        orig = t/f'original{week}.bs' if week else src/'zelda3.sfc'
        for kind, timeout in (('exit', 90), ('collision', 90), ('scroll', 120), ('map', 180), ('properties', 480)):
            if not week and kind not in ('exit', 'collision'):
                continue
            command = [str(t/f'original_overworld_{kind}_probe'), str(orig), str(assets), str(week)]
            if kind == 'properties':
                command.append(str(t/f'supplement{week}.sfc'))
            yield (f'overworld-{kind}-w{week}', command, dict(capture_output=True, text=True, timeout=timeout))


def execute_sword(t, assets, out, capture):
    """Run the original sword/exit scenarios using already-built shared objects."""
    rows, summaries = [], []
    # Standalone sword runner historically passes a plain capture callable.
    # Keep it serial rather than requiring that caller to change.
    if not isinstance(capture, OrderedCapture):
        capture = OrderedCapture(capture, 1)
    with capture.batch(sword_specs(t, assets)) as take:
        for week in range(1, 5):
            for sword in range(1, 4):
                label = f'starting-room-sword-w{week}-s{sword}'
                result = take(label)
                frames = read_csv(result.stdout)
                require_rows(frames, (5019, 4256, 3941, 1851)[week-1], ROOM_PROPERTY_FIELDS, label)
                validate_room_identities(frames, week)
                for r in frames:
                    assert int(r['steps']) > 0 and r['native_x'] == r['reference_x'] and r['native_y'] == r['reference_y'] and r['ref_pc'] == '808088', (label, 'step/coordinate/PC divergence', r)
                keys = 'week identity sword starts ends active_frames sparkle_frames free_frames'.split()
                cases = [dict(zip(keys, line.split(',')[1:], strict=True)) for line in result.stderr.splitlines() if line.startswith('SWORD_FINAL,')]
                assert [int(r['identity']) for r in cases] == list(range(1, 8)), (label, 'summary identities')
                for case in cases:
                    assert case['week'] == str(week) and case['sword'] == str(sword)
                    assert case['starts'] == case['ends'] == '2' and case['active_frames'] == '26'
                    assert int(case['sparkle_frames']) == (0 if sword == 1 else 8)
                    history = [r for r in frames if r['identity'] == case['identity']]
                    assert history[-1]['module'] == '4' and history[-1]['submodule'] == '0'
                    assert sum(r['module'] == '11' for r in history) == 18
                    assert case['free_frames'] == history[-1]['free_frames'], (label, 'free-frame summary mismatch', case)
                summaries.extend(cases)
                rows.extend(dict(sword=sword, **r) for r in frames)
                print(f'week={week} sword={sword} cases={len(cases)} frames={len(frames)}', flush=True)
    assert len(summaries) == 84 and len(rows) == 45201
    assert sum(int(r['steps']) for r in rows) == 364644060
    write_rows(out/'starting-room-sword-frames.csv', rows)
    write_rows(out/'starting-room-sword-summary.csv', summaries)
    print(f'PASS: {len(summaries)} fixtures, {len(rows)} logical frames', flush=True)
    return dict(sword_fixtures=len(summaries), sword_frames=len(rows))


MAP_CASES_PER_WEEK = 8382


def map_fixture_sequence(w):
    # All four linear directory entries (sc, sc+1, sc+8, sc+9) must exist.
    expected = [(w,sc,f,stage) for all_ in (0,1) for sc in range(64) if not all_ or sc+9<64 for f in (0,1) for stage in (('four','tilemap','upload') if all_ else ('one',))]
    expected += [(w,sc,f,'event') for sc in range(64) for f in range(2)]
    expected += [(w,sc,f,stage) for sc in range(64) if sc+9<64 for f in range(16) for stage in ('screen','screen_upload')]
    expected += [(w,sc,f,stage) for sc in range(64) for f in range(6) for stage in (('overlay','overlay_upload','chain_screen','chain_upload') if sc+9<64 else ('overlay','overlay_upload'))]
    expected += [(w,sc,f*18+step,'spotlight') for sc in range(64) for f in range(4) for step in range(18)]
    assert len(expected) == MAP_CASES_PER_WEEK
    return expected


def validate_map_rows(rows, week, label):
    require_rows(rows, MAP_CASES_PER_WEEK, ('wram_outside_scratch','sram','vram','cgram','oam'), label)
    assert [(int(x['week']),int(x['screen']),int(x['fixture']),x['stage']) for x in rows] == map_fixture_sequence(week), (label, 'fixture sequence')
    assert all(int(x['steps']) > 0 for x in rows), (label, 'nonpositive reference steps')


def execute_full(args,t,src,assets,out,hashes,report,capture,save_report,here,corpus,base=None,base_assets=None):
    rooms=[];routine=[];prefix=[];maps=[];collision=[];scroll=[]
    prefix_keys='week identity steps wram_raw wram_outside_scratch player_oam_scratch sram vram cgram oam screen x y scroll_x scroll_y'.split()
    with capture.batch(initial_specs(t, src, assets, args.suite)) as take:
        for w in (range(5) if args.suite=='full' else (0,)):
            r=take(f'overworld-exit-w{w}')
            rows=read_csv(r.stdout);require_rows(rows,248 if w else 304,('wram_outside_stack','vram','cgram','oam'),f'overworld-exit-w{w}');validate_exit_identities(rows,w);routine.extend(rows)
            label=f'overworld-collision-w{w}'
            r=take(label)
            cr=read_csv(r.stdout)
            expected_collision={'fine':16384 if w else 15008,'coarse':4096 if w else 3824}
            assert [(x['stage'],int(x['layout'])) for x in cr]==[(k,l) for l in range(2) for k in expected_collision],(label,'fixture sequence')
            assert all(int(x['week'])==w and int(x['cases'])==expected_collision[x['stage']] and int(x['steps'])>0 for x in cr),(label,'case counts')
            collision.extend(cr)
            if not w:continue
            label=f'overworld-scroll-w{w}'
            r=take(label)
            sr=read_csv(r.stdout)
            expected_scroll={'scroll':4608,'scroll_upload':1600,'transition':2304,'transition_upload':2304,'chain_map':392,'chain_scroll':3136,'chain_scroll_upload':1664}
            require_rows(sr,16008,('wram_outside_scratch','sram','vram','cgram','oam'),label)
            assert {stage:sum(x['stage']==stage for x in sr) for stage in expected_scroll}==expected_scroll,(label,'stage counts')
            assert all(int(x['week'])==w for x in sr),(label,'episode')
            assert len({(x['screen'],x['stage'],x['fixture']) for x in sr})==len(sr),(label,'duplicate fixture')
            scroll.extend(sr)
            label=f'overworld-map-w{w}'
            r=take(label)
            mr=read_csv(r.stdout)
            validate_map_rows(mr, w, label)
            maps.extend(mr)
            r=take(f'overworld-properties-w{w}')
            rows=read_csv(r.stdout)
            require_rows(rows,{1:4683,2:3920,3:3605,4:1515}[w],ROOM_PROPERTY_FIELDS,f'overworld-properties-w{w}')
            for x in rows:
                assert x['native_x']==x['reference_x'] and x['native_y']==x['reference_y'] and x['ref_pc']=='808088',('first coordinate/PC divergence',x)
            validate_room_identities(rows,w)
            for identity in range(1,8):
                rr=[x for x in rows if int(x['identity'])==identity]
                assert rr[-1]['module']=='4' and rr[-1]['submodule']=='0' and sum(x['module']=='11' for x in rr)==18
            rooms.extend(rows)
            pr=[dict(zip(prefix_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_FINAL,')];require_rows(pr,7,ROOM_PROPERTY_FIELDS,f'overworld-properties-prefix-w{w}');validate_prefix_identities(pr,w);prefix.extend(pr)
            print('week',w,'frames',len(rows),'outdoor-property cases',len(pr),flush=True)
    write_rows(out/'original-overworld-exit-comparison.csv',routine)
    if args.suite=='full':
        write_rows(out/'original-room-exit-comparison.csv',rooms);write_rows(out/'original-overworld-properties-comparison.csv',prefix)
        write_rows(out/'original-overworld-map-comparison.csv',maps)
        write_rows(out/'original-overworld-scroll-comparison.csv',scroll)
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
    report['counts']=dict(room_frames=len(rooms),exit_cases=len(routine),property_cases=len(prefix),traces=len(reg),map_cases=len(maps),collision_cases=sum(int(x['cases']) for x in collision),scroll_cases=len(scroll))
    if args.suite=='full':
        from track_a_gate import execute
        report['counts'].update(execute(t,assets,out,capture,require_rows,write_rows))
        report['counts'].update(execute_sword(t,assets,out,capture))
    report['status']='PASS';save_report()
    print('selected tests passed',args.suite,len(rooms),len(routine),len(prefix),len(reg),len(maps),flush=True)
