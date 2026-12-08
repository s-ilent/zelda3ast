#!/usr/bin/env python3
"""AST83 focused differential verification of the current checkout.
No source ROMs or generated assets are included in this checkpoint.
"""
import csv, hashlib, os, shutil, subprocess, sys, tempfile, zipfile
from pathlib import Path
here=Path(__file__).resolve().parent
corpus=Path(sys.argv[1]).resolve(); out=Path(sys.argv[2]).resolve();out.mkdir(parents=True,exist_ok=True)
source=here.parents[1]
import json
hashes=json.loads((here/'input-hashes.json').read_text())
def sha(b):return hashlib.sha256(b).hexdigest()
def run(args,**kw):return subprocess.run(args,check=True,**kw)
def write_rows(path,rows):
    assert rows
    with path.open('w',newline='') as f:
        wr=csv.DictWriter(f,fieldnames=list(rows[0]));wr.writeheader();wr.writerows(rows)
with tempfile.TemporaryDirectory() as tmp:
    t=Path(tmp)
    # Use the live checkout (including edits to tracked files), not a historical patch stack.
    src=t/'zelda3';src.mkdir()
    tracked=subprocess.check_output(['git','ls-files','-z'],cwd=source).decode().split('\0')
    for name in tracked:
        if not name.startswith(('src/','snes/','third_party/','assets/','other/')):continue
        p=source/name
        if not p.is_file():continue
        target=src/name;target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(p,target)
    print('verification source:',subprocess.check_output(['git','rev-parse','HEAD'],cwd=source,text=True).strip(),flush=True)
    inc=t/'include';inc.mkdir();(inc/'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
    with zipfile.ZipFile(corpus/'AST-PC-Corpus.zip') as z:
        us=z.read(next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc')))
        assert sha(us)==hashes['us'];(src/'zelda3.sfc').write_bytes(us)
        for w in range(1,5):
            orig=z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs')))
            supp=z.read(next(n for n in z.namelist() if f'(Week {w})' in n and n.endswith('.sfc')))
            assert sha(orig)==hashes[f'original_w{w}'] and sha(supp)==hashes[f'supplement_w{w}']
            (t/f'original{w}.bs').write_bytes(orig);(t/f'supplement{w}.sfc').write_bytes(supp)
    run([sys.executable,'assets/restool.py','--extract-from-rom'],cwd=src,stdout=subprocess.DEVNULL)
    assets=src/'zelda3_assets.dat'
    common=['cc','-O1','-ffunction-sections','-fdata-sections','-I.','-iquote','src','-I'+str(inc),'-DAST57_SCRATCH_AUDIT']
    units=[str(p.relative_to(src)) for p in sorted((src/'src').glob('*.c')) if p.name not in ('main.c','config.c','glsl_shader.c','opengl.c')]+[str(p.relative_to(src)) for p in sorted((src/'snes').glob('*.c'))]+['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
    objs=[]
    for i,unit in enumerate(units):
        obj=t/f'unit{i}.o';run(common+['-c',unit,'-o',str(obj)],cwd=src);objs.append(str(obj))
    for name in ('original_overworld_properties_probe','original_overworld_exit_probe','original_overworld_map_probe','original_overworld_collision_probe','original_overworld_scroll_probe','original_overworld_opening_probe','original_overworld_opening_chain_probe','original_overworld_iris_probe','original_overworld_walkout_probe','original_overworld_movement_probe','original_overworld_transition_probe','original_overworld_scroll_transition_probe','original_overworld_screen_transition_frames_probe','original_overworld_entrance_probe','original_overworld_reentry_probe','original_overworld_roundtrip_probe','original_overworld_actor_probe','original_overworld_extended_movement_probe','original_overworld_extended_transition_probe','original_overworld_apple_idle_probe','original_overworld_week4_probe','original_custom_actor_probe','original_weather_npc_probe','original_weather_departure_probe','original_weather_route_probe','original_weather_route_step_probe','original_weather_route_door_probe','original_weather_route_chain_probe','compare_probe'):
        run(common+[str(here/(name+'.c'))]+objs+['-Wl,--gc-sections','-lm']+(['-Wl,--wrap=cart_read,--wrap=cart_write'] if name in ('original_overworld_properties_probe','original_overworld_exit_probe','original_overworld_opening_probe','original_overworld_opening_chain_probe','original_overworld_iris_probe','original_overworld_walkout_probe','original_overworld_movement_probe','original_overworld_screen_transition_frames_probe','original_overworld_reentry_probe','original_overworld_roundtrip_probe','original_overworld_extended_movement_probe','original_overworld_extended_transition_probe','original_overworld_week4_probe') else [])+['-o',str(t/name)],cwd=src)
    print('compiled twenty-nine focused probes',flush=True)
    rooms=[];routine=[];prefix=[];maps=[];collision=[];scroll=[];opening=[];opening_chain=[];iris=[];walkout=[];movement=[];movement_positions=[];transitions=[];entrance=[];scroll_transition=[];transition_frames=[];entrance_activation=[];reentry=[];roundtrip=[];indoor_positions=[];actors=[];extra_movement=[];extra_positions=[];extra_transition=[];apple_idle=[];week4_frames=[];week4_positions=[];custom_actors=[];weather_npc=[];weather_route_chains=[]
    prefix_keys='week identity steps wram_raw wram_outside_scratch player_oam_scratch sram vram cgram oam screen x y scroll_x scroll_y'.split()
    opening_keys='week identity stage steps wram_raw wram_outside_scratch player_oam_scratch sram vram cgram oam module submodule'.split()
    move_keys='week identity frame queued_input applied_dpad previous_x previous_y x y previous_scroll_x previous_scroll_y scroll_x scroll_y stripe_request'.split()
    indoor_keys="week identity frame queued_input previous_x previous_y x y".split()
    for w in range(5):
        orig=t/f'original{w}.bs' if w else src/'zelda3.sfc'
        r=run([str(t/'original_overworld_exit_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=90)
        rows=list(csv.DictReader(r.stdout.splitlines()));assert len(rows)==(248 if w else 304)
        assert all(all(x[k]=='0' for k in ('wram_outside_stack','vram','cgram','oam')) for x in rows);routine.extend(rows)
        r=run([str(t/'original_overworld_collision_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=90)
        cr=list(csv.DictReader(r.stdout.splitlines()))
        expected={'fine':16384 if w else 15008,'coarse':4096 if w else 3824}
        assert len(cr)==4 and {(x['stage'],int(x['layout'])) for x in cr}=={(k,l) for k in expected for l in range(2)}
        assert all(int(x['week'])==w and int(x['cases'])==expected[x['stage']] and int(x['steps'])>0 for x in cr)
        collision.extend(cr)
        if not w:continue
        r=run([str(t/'original_overworld_transition_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=120)
        tr=list(csv.DictReader(r.stdout.splitlines()))
        expected_transitions={'edge':896,'special':520,'portal':2048,'rain':6144}
        assert len(tr)==sum(expected_transitions.values()) and {stage:sum(x['stage']==stage for x in tr) for stage in expected_transitions}==expected_transitions
        assert len({(x['screen'],x['stage'],x['fixture']) for x in tr})==len(tr)
        assert all(int(x['week'])==w and int(x['steps'])>0 and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in tr)
        er=[dict(zip(('week','stage','cases','steps'),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('ENTRANCE,')]
        assert len(er)==2 and {x['stage']:int(x['cases']) for x in er}=={'tiles':1024,'positions':7569}
        assert all(int(x['week'])==w and int(x['steps'])>0 for x in er)
        transitions.extend(tr);entrance.extend(er)
        r=run([str(t/'original_overworld_actor_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=120)
        ar=list(csv.DictReader(r.stdout.splitlines()))
        assert len(ar)==8192 and {(x['stage'],int(x['screen']),int(x['fixture'])) for x in ar}=={(stage,k,f) for stage in ('flute','buzzblob_draw') for k in range(16) for f in range(256)}
        assert all(int(x['week'])==w and int(x['steps'])>0 and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in ar)
        actors.extend(ar)
        r=run([str(t/'original_overworld_apple_idle_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=120)
        ai=list(csv.DictReader(r.stdout.splitlines()))
        assert len(ai)==4080 and {(x['stage'],int(x['screen']),int(x['fixture'])) for x in ai}=={('apple_idle',k,f) for k in range(16) for f in range(1,256)}
        assert all(int(x['week'])==w and int(x['steps'])>0 and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in ai)
        apple_idle.extend(ai)
        r=run([str(t/'original_custom_actor_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=180)
        ca=[dict(zip(('week','stage','cases','steps'),x,strict=True)) for x in csv.reader(r.stdout.splitlines())]
        expected_ca={'prep36':4096,'prep11':32768,'active11':7168,'chain11':2688}
        assert len(ca)==4 and {x['stage']:int(x['cases']) for x in ca}==expected_ca
        assert all(int(x['week'])==w and int(x['steps'])>0 for x in ca)
        custom_actors.extend(ca)
        r=run([str(t/'original_weather_npc_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=180)
        wn=[dict(zip(('week','stage','cases','steps'),x,strict=True)) for x in csv.reader(r.stdout.splitlines())]
        assert len(wn)==2 and {x['stage']:int(x['cases']) for x in wn}=={'weather36':98304,'hidden36':8192}
        assert all(int(x['week'])==w and int(x['steps'])>0 for x in wn)
        weather_npc.extend(wn)
        r=run([str(t/'original_weather_departure_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=180)
        wd=[dict(zip(('week','stage','cases','steps'),x,strict=True)) for x in csv.reader(r.stdout.splitlines())]
        assert len(wd)==1 and wd[0]['stage']=='departure36' and int(wd[0]['cases'])==32768
        assert int(wd[0]['week'])==w and int(wd[0]['steps'])>0
        weather_npc.extend(wd)
        r=run([str(t/'original_weather_route_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=300)
        wr=[dict(zip(('week','stage','cases','steps'),x,strict=True)) for x in csv.reader(r.stdout.splitlines())]
        assert len(wr)==2 and {x['stage']:int(x['cases']) for x in wr}=={'route_lifecycle36':131072,'alternate_hold36':65536}
        assert all(int(x['week'])==w and int(x['steps'])>0 for x in wr)
        weather_npc.extend(wr)
        r=run([str(t/'original_weather_route_step_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=600)
        ws=[dict(zip(('week','stage','cases','steps'),x,strict=True)) for x in csv.reader(r.stdout.splitlines())]
        assert len(ws)==2 and {x['stage']:int(x['cases']) for x in ws}=={'route_expiry36':180224,'route_walk36':212992}
        assert all(int(x['week'])==w and int(x['steps'])>0 for x in ws)
        weather_npc.extend(ws)
        r=run([str(t/'original_weather_route_door_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=300)
        wt=[dict(zip(('week','stage','cases','steps'),x,strict=True)) for x in csv.reader(r.stdout.splitlines())]
        assert len(wt)==2 and {x['stage']:int(x['cases']) for x in wt}=={'route_door36':131072,'route_door_upload36':32}
        assert all(int(x['week'])==w and int(x['steps'])>0 for x in wt)
        weather_npc.extend(wt)
        r=run([str(t/'original_weather_route_chain_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=120)
        wc=[dict(zip(('week','stage','legs','calls','steps','uploads','upload_steps'),x,strict=True)) for x in csv.reader(r.stdout.splitlines())]
        assert len(wc)==1 and wc[0]['stage']=='route_chain36' and int(wc[0]['week'])==w
        assert all(int(wc[0][k])==v for k,v in {'legs':128,'calls':24672,'uploads':16}.items())
        assert int(wc[0]['steps'])>0 and int(wc[0]['upload_steps'])>0
        weather_route_chains.extend(wc)
        r=run([str(t/'original_overworld_entrance_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=120)
        ea=list(csv.DictReader(r.stdout.splitlines()))
        expected_ea={'activate':22272,'terrain':300,'terrain_entrance':300,'door':96,'door_upload':32,'animation':816,'animation_upload':144}
        assert len(ea)==23960 and {stage:sum(x['stage']==stage for x in ea) for stage in expected_ea}==expected_ea
        assert len({(x['screen'],x['stage'],x['fixture']) for x in ea})==len(ea)
        assert all(int(x['week'])==w and int(x['steps'])>0 and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in ea)
        assert f'TERRAIN_ACTIVATIONS,{w},'+str({1:60,2:70,3:74,4:75}[w]) in r.stderr.splitlines()
        entrance_activation.extend(ea)
        r=run([str(t/'original_overworld_scroll_transition_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=180)
        st=list(csv.DictReader(r.stdout.splitlines()))
        expected_scroll_transition={'rebuild':784,'initial':784,'initial_upload':784,'aux':128,'aux_upload0':128,'aux_finish':128,'aux_upload1':128,'map_gfx':98,'map_gfx_upload':98,'reload':768,'camera':14336,'scroll_rebuild':182,'scroll_initial':182,'scroll_initial_upload':182,'scroll_start':182,'scroll_start_upload':91,'scroll_run':5824,'scroll_run_upload':2912,'scroll_ease':1554,'scroll_ease_upload':758,'start':768,'ease':6528,'finalize':980}
        assert len(st)==38307 and {stage:sum(x['stage']==stage for x in st) for stage in expected_scroll_transition}==expected_scroll_transition
        assert len({(x['screen'],x['stage'],x['fixture']) for x in st})==len(st)
        assert all(int(x['week'])==w and int(x['steps'])>0 and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in st)
        scroll_transition.extend(st)
        r=run([str(t/'original_overworld_scroll_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=120)
        sr=list(csv.DictReader(r.stdout.splitlines()))
        expected_scroll={'scroll':4608,'scroll_upload':1600,'transition':2304,'transition_upload':2304,'chain_map':392,'chain_scroll':3136,'chain_scroll_upload':1664}
        assert len(sr)==16008 and {stage:sum(x['stage']==stage for x in sr) for stage in expected_scroll}==expected_scroll
        assert all(int(x['week'])==w and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in sr)
        scroll.extend(sr)
        r=run([str(t/'original_overworld_map_probe'),str(orig),str(assets),str(w)],capture_output=True,text=True,timeout=180)
        mr=list(csv.DictReader(r.stdout.splitlines()))
        assert len(mr)==8082
        assert {stage:sum(x['stage']==stage for x in mr) for stage in ('one','four','tilemap','upload','event','screen','screen_upload','overlay','overlay_upload','chain_screen','chain_upload','spotlight')}=={'one':128,'four':98,'tilemap':98,'upload':98,'event':128,'screen':784,'screen_upload':784,'overlay':384,'overlay_upload':384,'chain_screen':294,'chain_upload':294,'spotlight':4608}
        assert all(all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in mr)
        maps.extend(mr)
        r=run([str(t/'original_overworld_properties_probe'),str(orig),str(assets),str(w),str(t/f'supplement{w}.sfc')],capture_output=True,text=True,timeout=480)
        rows=list(csv.DictReader(r.stdout.splitlines()));assert len(rows)=={1:4683,2:3920,3:3605,4:1515}[w]
        assert all(all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) and x['native_x']==x['reference_x'] and x['native_y']==x['reference_y'] and x['ref_pc']=='808088' for x in rows)
        for identity in range(1,8):
            rr=[x for x in rows if int(x['identity'])==identity]
            assert rr[-1]['module']=='4' and rr[-1]['submodule']=='0' and sum(x['module']=='11' for x in rr)==18
        rooms.extend(rows)
        pr=[dict(zip(prefix_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_FINAL,')];assert len(pr)==7 and all(all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in pr);prefix.extend(pr)
        for name,dst,stages in (
            ('original_overworld_opening_probe',opening,{'frame0':(8,1),'frame1':(8,2),'frame2':(16,0)}),
            ('original_overworld_opening_chain_probe',opening_chain,{'spc':(8,1),'overlay':(8,2),'overlay_upload':(8,2),'screen':(16,0),'screen_upload':(16,0)})):
            r=run([str(t/name),str(orig),str(assets),str(w),str(t/f'supplement{w}.sfc')],capture_output=True,text=True,timeout=480)
            prior=list(csv.DictReader(r.stdout.splitlines()));assert prior==rows
            ch=[dict(zip(opening_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            assert len(ch)==7*len(stages) and {(int(x['identity']),x['stage']) for x in ch}=={(i,stage) for i in range(1,8) for stage in stages}
            assert all(int(x['week'])==w and int(x['steps'])>0 and (int(x['module']),int(x['submodule']))==stages[x['stage']] and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in ch)
            dst.extend(ch)
        if w <= 2:
            r=run([str(t/'original_overworld_iris_probe'),str(orig),str(assets),str(w),str(t/f'supplement{w}.sfc')],capture_output=True,text=True,timeout=480)
            assert list(csv.DictReader(r.stdout.splitlines()))==rows
            ch=[dict(zip(opening_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            assert [x for x in ch if x['stage'].startswith('frame')]==opening[-21:]
            ir=[x for x in ch if x['stage'].startswith('iris')]
            assert len(ch)==147 and len(ir)==126 and {(int(x['identity']),x['stage']) for x in ir}=={(i,f'iris{n}') for i in range(1,8) for n in range(18)}
            assert all(int(x['week'])==w and int(x['steps'])>0 and (int(x['module']),int(x['submodule']))==((9,10) if x['stage']=='iris17' else (16,1)) and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in ir)
            iris.extend(ir)
            r=run([str(t/'original_overworld_walkout_probe'),str(orig),str(assets),str(w),str(t/f'supplement{w}.sfc')],capture_output=True,text=True,timeout=480)
            assert list(csv.DictReader(r.stdout.splitlines()))==rows
            ch2=[dict(zip(opening_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            assert [x for x in ch2 if not x['stage'].startswith('walk')]==ch
            wo=[x for x in ch2 if x['stage'].startswith('walk')]
            assert len(ch2)==259 and len(wo)==112 and {(int(x['identity']),x['stage']) for x in wo}=={(i,f'walk{n}') for i in range(1,8) for n in range(16)}
            assert all(int(x['week'])==w and int(x['steps'])>0 and (int(x['module']),int(x['submodule']))==((9,0) if x['stage']=='walk15' else (9,10)) and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in wo)
            walkout.extend(wo)
            r=run([str(t/'original_overworld_reentry_probe'),str(orig),str(assets),str(w),str(t/f'supplement{w}.sfc')],capture_output=True,text=True,timeout=480)
            assert list(csv.DictReader(r.stdout.splitlines()))==rows
            rc=[dict(zip(opening_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            rn=16 if w==1 else 2
            rs={**{f'reentry{j}':(9,0) if j<rn-1 else (15,0) for j in range(rn)},**{f'close{j}':(15,1) if j<17 else (6,0) for j in range(18)},'dungeon_entrance':(6,0)}
            rr=[x for x in rc if x['stage'] in rs]
            assert [x for x in rc if x['stage'] not in rs]==ch2
            assert len(rr)==7*len(rs) and {(int(x['identity']),x['stage']) for x in rr}=={(i,stage) for i in range(1,8) for stage in rs}
            assert all(int(x['week'])==w and int(x['steps'])>0 and (int(x['module']),int(x['submodule']))==rs[x['stage']] and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in rr)
            reentry.extend(rr)
            r=run([str(t/'original_overworld_roundtrip_probe'),str(orig),str(assets),str(w),str(t/f'supplement{w}.sfc')],capture_output=True,text=True,timeout=480)
            assert list(csv.DictReader(r.stdout.splitlines()))==rows
            rt=[dict(zip(opening_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            assert [x for x in rt if not x['stage'].startswith('reload')]==[x for x in rc if x['stage']!='dungeon_entrance']
            rf=[x for x in rt if x['stage'].startswith('reload')]
            assert len(rf)==357 and {(int(x['identity']),x['stage']) for x in rf}=={(i,f'reload{j}') for i in range(1,8) for j in range(51)}
            assert all(int(x['week'])==w and int(x['steps'])>0 and (int(x['module']),int(x['submodule']))==(7,15 if int(x['stage'][6:])<18 else 0) and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in rf)
            ip=[dict(zip(indoor_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('INSIDE96,')]
            assert len(ip)==224 and {(int(x['identity']),int(x['frame'])) for x in ip}=={(i,j) for i in range(1,8) for j in range(32)}
            assert all(int(x['week'])==w for x in ip)
            for i in range(1,8):
                m=[x for x in ip if int(x['identity'])==i]
                assert [int(x['queued_input']) for x in m]==[16]*16+[32]*16
                assert any(int(x['y'])<int(x['previous_y']) for x in m) and any(int(x['y'])>int(x['previous_y']) for x in m)
                assert all((a['x'],a['y'])==(b['previous_x'],b['previous_y']) for a,b in zip(m,m[1:]))
            roundtrip.extend(rf);indoor_positions.extend(ip)
            r=run([str(t/'original_overworld_movement_probe'),str(orig),str(assets),str(w),str(t/f'supplement{w}.sfc')],capture_output=True,text=True,timeout=480)
            assert list(csv.DictReader(r.stdout.splitlines()))==rows
            ch3=[dict(zip(opening_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            assert [x for x in ch3 if not x['stage'].startswith('free')]==ch2
            n=162 if w==1 else 124
            fr=[x for x in ch3 if x['stage'].startswith('free')]
            assert len(fr)==7*n and {(int(x['identity']),x['stage']) for x in fr}=={(i,f'free{j}') for i in range(1,8) for j in range(n)}
            assert all(int(x['week'])==w and int(x['steps'])>0 and (int(x['module']),int(x['submodule']))==(9,0) and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in fr)
            mv=[dict(zip(move_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_MOVE,')]
            assert len(mv)==7*n and {(int(x['identity']),int(x['frame'])) for x in mv}=={(i,j) for i in range(1,8) for j in range(n)}
            assert all(int(x['week'])==w for x in mv)
            for i in range(1,8):
                m=[x for x in mv if int(x['identity'])==i]
                assert any(x['x']!=x['previous_x'] for x in m) and any(x['y']!=x['previous_y'] for x in m)
                assert any(x['stripe_request']=='1' for x in m)
                assert {1,2,4,8}<={int(x['applied_dpad']) for x in m}
                assert all((a['x'],a['y'],a['scroll_x'],a['scroll_y'])==(b['previous_x'],b['previous_y'],b['previous_scroll_x'],b['previous_scroll_y']) for a,b in zip(m,m[1:]))
            movement.extend(fr);movement_positions.extend(mv)
            if w==2:
                r=run([str(t/'original_overworld_extended_movement_probe'),str(orig),str(assets),str(w),str(t/f'supplement{w}.sfc')],capture_output=True,text=True,timeout=480)
                assert list(csv.DictReader(r.stdout.splitlines()))==rows
                ext=[dict(zip(opening_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
                assert [x for x in ext if not x['stage'].startswith('free') or int(x['stage'][4:])<124]==ch3
                ex=[x for x in ext if x['stage'].startswith('free') and int(x['stage'][4:])>=124]
                assert len(ex)==266 and {(int(x['identity']),x['stage']) for x in ex}=={(i,f'free{j}') for i in range(1,8) for j in range(124,162)}
                assert all(int(x['week'])==w and int(x['steps'])>0 and (int(x['module']),int(x['submodule']))==(9,0) and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in ex)
                ep=[dict(zip(move_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_MOVE,')]
                assert [x for x in ep if int(x['frame'])<124]==mv
                xp=[x for x in ep if int(x['frame'])>=124]
                assert len(xp)==266 and {(int(x['identity']),int(x['frame'])) for x in xp}=={(i,j) for i in range(1,8) for j in range(124,162)}
                for i in range(1,8):
                    path=[x for x in ep if int(x['identity'])==i]
                    assert all((a['x'],a['y'],a['scroll_x'],a['scroll_y'])==(b['previous_x'],b['previous_y'],b['previous_scroll_x'],b['previous_scroll_y']) for a,b in zip(path,path[1:]))
                extra_movement.extend(ex);extra_positions.extend(xp)
            if w==1:
                r=run([str(t/'original_overworld_screen_transition_frames_probe'),str(orig),str(assets),str(w),str(t/f'supplement{w}.sfc')],capture_output=True,text=True,timeout=480)
                assert list(csv.DictReader(r.stdout.splitlines()))==rows
                ch4=[dict(zip(opening_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
                tf=[x for x in ch4 if x['stage']=='edge' or x['stage'].startswith('trans')]
                assert [x for x in ch4 if x['stage']!='edge' and not x['stage'].startswith('trans')]==ch2
                assert len(tf)==133 and {(int(x['identity']),x['stage']) for x in tf}=={(i,stage) for i in range(1,8) for stage in ['edge']+[f'trans{j}' for j in range(18)]}
                assert all(int(x['week'])==1 and int(x['steps'])>0 and int(x['module'])==9 and int(x['submodule'])==(1 if x['stage']=='edge' else min(6,int(x['stage'][5:])+2)) and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in tf)
                transition_frames.extend(tf)
                r=run([str(t/'original_overworld_extended_transition_probe'),str(orig),str(assets),str(w),str(t/f'supplement{w}.sfc')],capture_output=True,text=True,timeout=480)
                assert list(csv.DictReader(r.stdout.splitlines()))==rows
                ext=[dict(zip(opening_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
                assert [x for x in ext if not x['stage'].startswith('trans') or int(x['stage'][5:])<18]==ch4
                ex=[x for x in ext if x['stage'].startswith('trans') and int(x['stage'][5:])>=18]
                assert len(ex)==35 and {(int(x['identity']),x['stage']) for x in ex}=={(i,f'trans{j}') for i in range(1,8) for j in range(18,23)}
                assert all(int(x['week'])==1 and int(x['steps'])>0 and (int(x['module']),int(x['submodule']))==(9,6) and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in ex)
                extra_transition.extend(ex)
        if w==4:
            r=run([str(t/'original_overworld_week4_probe'),str(orig),str(assets),str(w),str(t/f'supplement{w}.sfc')],capture_output=True,text=True,timeout=480)
            assert list(csv.DictReader(r.stdout.splitlines()))==rows
            wh=[dict(zip(opening_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            assert [x for x in wh if x['stage'].startswith('frame')]==opening[-21:]
            stages={**{f'iris{j}':(16,1) if j<17 else (9,9) for j in range(18)},**{f'door{j}':(9,9) if j<17 else (9,10) for j in range(18)},**{f'walk{j}':(9,10) if j<35 else (9,0) for j in range(36)},**{f'free{j}':(9,0) for j in range(82)}}
            wr=[x for x in wh if x['stage'] in stages]
            assert len(wh)==1099 and len(wr)==1078 and {(int(x['identity']),x['stage']) for x in wr}=={(i,stage) for i in range(1,8) for stage in stages}
            assert all(int(x['week'])==4 and int(x['steps'])>0 and (int(x['module']),int(x['submodule']))==stages[x['stage']] and all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in wr)
            wp=[dict(zip(move_keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_MOVE,')]
            assert len(wp)==574 and {(int(x['identity']),int(x['frame'])) for x in wp}=={(i,j) for i in range(1,8) for j in range(82)}
            assert all(int(x['week'])==4 for x in wp)
            for i in range(1,8):
                path=[x for x in wp if int(x['identity'])==i]
                assert any(x['x']!=x['previous_x'] for x in path) and any(x['y']!=x['previous_y'] for x in path)
                assert {1,2,4,8}<={int(x['applied_dpad']) for x in path}
                assert all(x['stripe_request']=='0' for x in path)  # This local W4 route requests no stripes.
                assert all((a['x'],a['y'],a['scroll_x'],a['scroll_y'])==(b['previous_x'],b['previous_y'],b['previous_scroll_x'],b['previous_scroll_y']) for a,b in zip(path,path[1:]))
            week4_frames.extend(wr);week4_positions.extend(wp)
        print('week',w,'frames',len(rows),'outdoor-property cases',len(pr),'opening frames',21,'opening chain stages',35,flush=True)
    write_rows(out/'original-room-exit-comparison.csv',rooms);write_rows(out/'original-overworld-exit-comparison.csv',routine);write_rows(out/'original-overworld-properties-comparison.csv',prefix)
    write_rows(out/'original-overworld-map-comparison.csv',maps)
    write_rows(out/'original-overworld-collision-comparison.csv',collision)
    write_rows(out/'original-overworld-scroll-comparison.csv',scroll)
    write_rows(out/'original-overworld-opening-frames.csv',opening)
    write_rows(out/'original-overworld-opening-chain.csv',opening_chain)
    write_rows(out/'original-overworld-iris-frames.csv',iris)
    write_rows(out/'original-overworld-walkout-frames.csv',walkout)
    write_rows(out/'original-overworld-movement-frames.csv',movement)
    write_rows(out/'original-overworld-movement-positions.csv',movement_positions)
    write_rows(out/'original-overworld-transition-comparison.csv',transitions)
    write_rows(out/'original-overworld-entrance-lookup.csv',entrance)
    write_rows(out/'original-overworld-scroll-transition-comparison.csv',scroll_transition)
    write_rows(out/'original-overworld-screen-transition-frames.csv',transition_frames)
    write_rows(out/'original-overworld-entrance-activation.csv',entrance_activation)
    write_rows(out/'original-overworld-reentry-frames.csv',reentry)
    write_rows(out/'original-overworld-roundtrip-frames.csv',roundtrip)
    write_rows(out/'original-overworld-roundtrip-positions.csv',indoor_positions)
    write_rows(out/'original-overworld-actor-comparison.csv',actors)
    write_rows(out/'original-overworld-extended-movement-frames.csv',extra_movement)
    write_rows(out/'original-overworld-extended-movement-positions.csv',extra_positions)
    write_rows(out/'original-overworld-extended-transition-frames.csv',extra_transition)
    write_rows(out/'original-overworld-apple-idle-comparison.csv',apple_idle)
    write_rows(out/'original-overworld-week4-frames.csv',week4_frames)
    write_rows(out/'original-overworld-week4-positions.csv',week4_positions)
    write_rows(out/'original-custom-actor-comparison.csv',custom_actors)
    write_rows(out/'original-weather-npc-comparison.csv',weather_npc)
    write_rows(out/'original-weather-route-chain-comparison.csv',weather_route_chains)
    control={r['test']:r['control_sha256'] for r in csv.DictReader((here/'ast81-regression.csv').open())}
    reg=[];env=dict(os.environ);env.pop('AST53_US_COMPARE',None);env.pop('AST61_FIXTURE',None);env.pop('AST53_DETAIL',None)
    def check(name,data):
        h=sha(data);assert h==control[name],(name,h,control[name]);reg.append(dict(test=name,candidate_sha256=h,control_sha256=control[name],result='PASS'))
    for name,n in [('us-native.raw',120),('us-diff.raw',10)]:
        e=dict(env)
        if n==10:e['AST53_US_COMPARE']='1'
        data=run([str(t/'compare_probe'),str(src/'zelda3.sfc'),str(assets),str(n)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,env=e,timeout=90).stdout
        check(name,data)
    for w in range(1,5):
        with zipfile.ZipFile(corpus/f'ast{w}.zip') as z:
            b=z.read(next(n for n in z.namelist() if n.endswith('.smc')));b=b[len(b)%32768:]
        assert sha(b)==hashes[f'restored_w{w}'];p=t/'restored.sfc';p.write_bytes(b)
        for f in ('cold','carry'):
            e=dict(env)
            if f=='carry':e['AST61_FIXTURE']=f
            data=run([str(t/'compare_probe'),str(p),str(assets),'post-logo'],capture_output=True,env=e,timeout=90).stdout
            check(f'smoke-{w}-{f}.csv',data)
    write_rows(out/'ast83-regression.csv',reg)
    print('all focused tests passed',len(rooms),len(routine),len(prefix),len(reg),len(maps),sum(int(x['cases']) for x in collision),len(scroll),len(opening),len(opening_chain),len(iris),len(walkout),len(movement),len(transitions),sum(int(x['cases']) for x in entrance),len(scroll_transition),len(transition_frames),len(entrance_activation),len(reentry),len(roundtrip),len(actors),len(extra_movement),len(extra_transition),len(apple_idle),len(week4_frames),sum(int(x['cases']) for x in custom_actors),sum(int(x['cases']) for x in weather_npc),sum(int(x['legs']) for x in weather_route_chains),sum(int(x['calls']) for x in weather_route_chains),sum(int(x['uploads']) for x in weather_route_chains),flush=True)
