"""Track A mandatory additional original world comparisons, shared by both gates."""
from verification_integrity import read_csv, validate_room_identities
from full_gate_cases import ROOM_PROPERTY_FIELDS

PROBES = ["original_overworld_loading_reconcile_probe","original_overworld_transition_probe","original_overworld_scroll_transition_probe","original_overworld_entrance_probe","original_overworld_reentry_reconcile_probe","original_overworld_actor_probe","original_custom_actor_probe","original_buzzblob_active_probe","original_weather_route_chain_probe","original_witch_idle_probe","original_ledge_hop_probe","original_oam_prep_probe","original_crab_active_probe","original_palette_rows_probe","original_vertical_hop_probe","original_swimming_probe","original_waterfall_probe","original_room_actor_prep_probe","original_fairy_movement_probe","original_fairy_active_probe","original_cached_exit_probe","original_waterdrop_probe","original_potion_prep_probe","original_potion_active_probe","original_armos_active_probe","original_octorok_prep_probe","original_octorok_active_probe","original_no_prize_death_probe","original_intraroom_stairs_probe","original_spiral_stairs_probe","original_locked_door_probe","original_interroom_stairs_probe","original_falling_transition_probe","original_room_puzzle_probe","original_sword_door_probe","original_boss_return_probe","original_floor_hud_probe","original_boss_prize_tag_probe"]
WRAPPED = ('original_overworld_loading_reconcile_probe','original_overworld_reentry_reconcile_probe','original_spiral_stairs_probe','original_locked_door_probe','original_interroom_stairs_probe','original_falling_transition_probe','original_room_puzzle_probe','original_sword_door_probe','original_boss_return_probe','original_boss_prize_tag_probe')
COUNTS = dict(loading_frames=84,iris_frames=252,walkout_frames=224,movement_frames=2002,transition_cases=38432,entrance_lookups=34372,scroll_transition_cases=153228,screen_transition_frames=126,screen_transition_edges=7,entrance_activation_cases=95840,reentry_frames=378,dungeon_entrance_prefixes=14,dungeon_roundtrip_frames=714,indoor_movement_frames=448,actor_cases=49088,extended_movement_frames=266,extended_transition_frames=35,week4_outdoor_frames=1078,custom_actor_cases=186880,week3_outdoor_frames=812,opening_stage_cases=140,buzzblob_active_cases=65536,buzzblob_hit_timer_cases=16384,buzzblob_combat_cases=262144,buzzblob_recoil_cases=131072,weather_route_calls=98688,weather_route_uploads=64,weather_route_legs=512,weather_crossing_frames=693,weather_crossing_movement_frames=504,witch_idle_cases=262144,witch_boundary_cases=262144,ledge_hop_calls=79872,ledge_hop_landings=2048,ledge_crossing_frames=371,oam_prep_cases=65536,oam_prep_clipped=32256,oam_prep_killed=12096,exploration_frames=6475,exploration_crossings=7,crab_active_cases=65536,palette_rows_cases=32768,extended_exploration_frames=7700,extended_exploration_crossings=14,vertical_hop_calls=200832,vertical_hop_landings=6144,vertical_hop_wet_landings=4096,swimming_calls=65536,swimming_moved=12704,waterfall_actor_cases=32768,waterfall_splash_cases=18432,waterfall_dispatch_cases=18432,waterfall_trigger_cases=1280,waterfall_crossing_frames=2100,waterfall_swimming_moves=1085,room_actor_prep_cases=25600,shop_item_spawns=5120,shore_frames=1988,shore_entries=7,fairy_movement_cases=65536,fairy_active_cases=131072,cached_exit_cases=23552,cave_roundtrip_frames=1407,cave_roundtrip_exits=7,water_drop_calls=70720,water_drop_landings=2048,water_drop_frames=4655,water_drop_swim_moves=1330,potion_prep_cases=16384,potion_prep_children=61440,land_entry_frames=931,land_entries=7,potion_active_cases=147456,potion_active_updates=65536,potion_rollbacks=18432,potion_heals=4608,potion_roundtrip_frames=2044,potion_roundtrip_exits=7,river_route_frames=7000,river_crossings=7,river_post_scroll_moves=567,armos_active_cases=131072,eastern_path_frames=8309,eastern_path_moved=7462,eastern_path_new_moves=749,octorok_prep_calls=65536,octorok_active_cases=393216,no_prize_death_cases=131072,intraroom_stair_chains=936,intraroom_stair_calls=55224,pit_classifications=262144,spiral_stair_chains=84,spiral_stair_calls=17472,locked_door_attempts=4032,locked_door_frames=32256,interroom_stair_chains=12,interroom_stair_calls=2076,fall_chains=153,fall_calls=16983,pit_recovery_chains=684,pit_recovery_calls=4788,room_puzzle_cases=16448,pressure_plate_attempts=16,pressure_plate_calls=64,boss_shutter_cases=6912,sword_door_cases=116160,sword_door_uploads=38720,sword_curtain_cuts=17408,boss_return_chains=128,boss_return_ticks=12800,boss_return_loads=168,boss_return_in_place=8,floor_hud_cases=180224,floor_hud_chains=256,floor_hud_uploads=512,boss_prize_cases=30240,boss_prize_owned=6912,boss_prize_spawned=7776,boss_prize_full=7776,boss_prize_undefeated=7776)

REQUIRED_CASES = ({f'overworld-{kind}-w{w}' for kind in ('loading','transition','scroll-transition','entrance-activation') for w in range(1,5)}
                  | {f'overworld-reentry-w{w}' for w in (1,2)}
                  | {f'overworld-roundtrip-w{w}' for w in (1,2)}
                  | {f'overworld-actor-w{w}' for w in range(1,5)}
                  | {f'overworld-extended-w{w}' for w in (1,2,3,4)}
                  | {f'overworld-custom-actor-w{w}' for w in range(1,5)}
                  | {f'overworld-opening-stages-w{w}' for w in range(1,5)}
                  | {f'overworld-buzzblob-active-w{w}' for w in range(1,5)}
                  | {f'weather-route-chain-w{w}' for w in range(1,5)}
                  | {f'overworld-witch-idle-w{w}' for w in range(1,5)}
                  | {f'overworld-ledge-hop-w{w}' for w in range(1,5)}
                  | {f'overworld-oam-prep-w{w}' for w in range(1,5)}
                  | {f'overworld-crab-active-w{w}' for w in range(1,5)}
                  | {f'overworld-palette-rows-w{w}' for w in range(1,5)}
                  | {f'overworld-{kind}-w{w}' for kind in ('vertical-hop','swimming','waterfall','room-actor-prep','fairy-movement','fairy-active','cached-exit','water-drop-recoil','potion-prep','potion-active','armos-active','octorok-prep','octorok-active','no-prize-death','intraroom-stairs','spiral-stairs','locked-door','interroom-stairs','falling-transition','room-puzzle','sword-door','boss-return','floor-hud','boss-prize-tag') for w in range(1,5)}
                  | {'overworld-eastern-grounds-w1','overworld-river-crossing-w1','overworld-potion-roundtrip-w1','overworld-land-entry-w1','overworld-water-drop-w1','overworld-cave-roundtrip-w1','overworld-shore-entry-w1','overworld-waterfall-crossing-w1','overworld-weather-crossing-w1','overworld-ledge-crossing-w1','overworld-exploration-w1','overworld-extended-exploration-w1'})

def probe_specs(t, assets):
    """All commands use immutable inputs and separate process-local state."""
    for w in range(1, 5):
        orig = t / f'original{w}.bs'
        common = [str(orig), str(assets), str(w)]
        supplement = str(t / f'supplement{w}.sfc')
        cases = [
            ('loading', 'loading_reconcile', [supplement], 480),
            ('opening-stages', 'loading_reconcile', [supplement, 'direct-opening'], 480),
            ('transition', 'transition', [], 180),
            ('scroll-transition', 'scroll_transition', [], 180),
            ('entrance-activation', 'entrance', [], 120),
            ('actor', 'actor', [], 120),
            ('custom-actor', 'custom_actor', [], 180),
            ('buzzblob-active', 'buzzblob_active', [], 180),
            ('witch-idle', 'witch_idle', [], 180),
            ('weather-route-chain', 'weather_route_chain', [], 180),
            ('ledge-hop', 'ledge_hop', [], 180),
            ('oam-prep', 'oam_prep', [], 180),
            ('crab-active', 'crab_active', [], 180),
            ('palette-rows', 'palette_rows', [], 180),
            ('vertical-hop', 'vertical_hop', [], 180),
            ('swimming', 'swimming', [], 180),
            ('waterfall', 'waterfall', [], 180),
            ('room-actor-prep', 'room_actor_prep', [], 180),
            ('fairy-movement', 'fairy_movement', [], 180),
            ('fairy-active', 'fairy_active', [], 180),
            ('cached-exit', 'cached_exit', [], 180),
            ('water-drop-recoil', 'waterdrop', [], 180),
            ('potion-prep', 'potion_prep', [], 180),
            ('potion-active', 'potion_active', [], 180),
            ('armos-active', 'armos_active', [], 180),
            ('octorok-prep', 'octorok_prep', [], 180),
            ('octorok-active', 'octorok_active', [], 180),
            ('no-prize-death', 'no_prize_death', [], 180),
            ('intraroom-stairs', 'intraroom_stairs', [], 180),
            ('spiral-stairs', 'spiral_stairs', [supplement], 180),
            ('locked-door', 'locked_door', [supplement], 180),
            ('interroom-stairs', 'interroom_stairs', [supplement], 180),
            ('falling-transition', 'falling_transition', [supplement], 180),
            ('room-puzzle', 'room_puzzle', [supplement], 180),
            ('sword-door', 'sword_door', [supplement], 180),
            ('boss-return', 'boss_return', [supplement], 180),
            ('floor-hud', 'floor_hud', [], 180),
            ('boss-prize-tag', 'boss_prize_tag', [supplement], 180),
            ('extended', 'loading_reconcile', [supplement, 'extended'], 480),
        ]
        if w == 1:
            cases += [('weather-crossing', 'loading_reconcile', [supplement, 'crossing'], 480),
                      ('ledge-crossing', 'loading_reconcile', [supplement, 'ledge-crossing'], 480),
                      ('exploration', 'loading_reconcile', [supplement, 'exploration'], 480),
                      ('extended-exploration', 'loading_reconcile', [supplement, 'extended-exploration'], 480),
                      ('waterfall-crossing', 'loading_reconcile', [supplement, 'waterfall-crossing'], 480),
                      ('shore-entry', 'loading_reconcile', [supplement, 'shore-entry'], 480),
                      ('cave-roundtrip', 'loading_reconcile', [supplement, 'cave-roundtrip'], 480),
                      ('water-drop', 'loading_reconcile', [supplement, 'water-drop'], 480),
                      ('river-crossing', 'loading_reconcile', [supplement, 'river-crossing'], 480),
                      ('land-entry', 'loading_reconcile', [supplement, 'land-entry'], 480),
                      ('potion-roundtrip', 'loading_reconcile', [supplement, 'potion-roundtrip'], 480),
                      ('eastern-grounds', 'loading_reconcile', [supplement, 'eastern-grounds'], 480)]
        if w <= 2:
            cases += [('reentry', 'reentry_reconcile', [supplement], 480),
                      ('roundtrip', 'reentry_reconcile', [supplement, 'roundtrip'], 480)]
        for label, name, extra, timeout in cases:
            exe = t / ('original_custom_actor_probe' if name == 'custom_actor' else 'original_buzzblob_active_probe' if name == 'buzzblob_active' else f'original_{name}_probe' if name in ('witch_idle','weather_route_chain','ledge_hop','oam_prep','crab_active','palette_rows','vertical_hop','swimming','waterfall','room_actor_prep','fairy_movement','fairy_active','cached_exit','waterdrop','potion_prep','potion_active','armos_active','octorok_prep','octorok_active','no_prize_death','intraroom_stairs','spiral_stairs','locked_door','interroom_stairs','falling_transition','room_puzzle','sword_door','boss_return','floor_hud','boss_prize_tag') else f'original_overworld_{name}_probe')
            yield (f'weather-route-chain-w{w}' if label == 'weather-route-chain' else f'overworld-{label}-w{w}', [str(exe), *common, *extra],
                   dict(capture_output=True, text=True, timeout=timeout))


def execute(t,assets,out,capture,require_rows,write_rows):
    specs = list(probe_specs(t, assets))
    assert {label for label, _, _ in specs} == REQUIRED_CASES
    # Separate working directories prevent accidental relative-file sharing.
    for label, _, kwargs in specs:
        work = t / 'world-probe-work' / label
        work.mkdir(parents=True)
        kwargs['cwd'] = work
    with capture.batch(specs) as take:
        return validate_results(out,take,require_rows,write_rows)


def validate_results(out,capture,require_rows,write_rows):
    load_frames=[];iris_walkout=[];movement=[];movement_positions=[];transitions=[];entrance_lookups=[];scroll_transition=[];transition_frames=[];entrance_activation=[];reentry=[];roundtrips=[];inside=[];actors=[];extended_frames=[];extended_positions=[];custom_actors=[];week3_frames=[];week3_positions=[];opening_stages=[];buzzblob=[];weather_routes=[];weather_crossing=[];crossing_positions=[];witch_idle=[];ledge_hops=[];ledge_crossing=[];ledge_states=[];oam_prep=[];exploration=[];exploration_states=[];crabs=[];palette_rows=[];extended_exploration=[];extended_exploration_states=[];vertical_hops=[];swimming=[];waterfalls=[];waterfall_crossing=[];waterfall_states=[];waterfall_moves=0;room_actor_prep=[];shore_frames=[];shore_states=[];fairy_movement=[];fairy_active=[];cached_exits=[];cave_frames=[];cave_states=[];cave_exits=0;water_drop=[];water_drop_frames=[];water_drop_states=[];water_drop_swim_moves=0;potion_preps=[];land_frames=[];land_states=[];land_entries=[];potion_active=[];potion_roundtrip=[];potion_states=[];potion_actors=[];potion_exits=0;river_frames=[];river_states=[];river_crossings=0;river_post_scroll_moves=0;armos=[];eastern_frames=[];eastern_states=[];octorok_prep=[];octorok_active=[];intraroom_stairs=[];spiral_stairs=[];locked_doors=[];interroom_stairs=[];falling_transitions=[];room_puzzles=[];sword_doors=[];no_prize_death=[];boss_returns=[];floor_hud=[];boss_prize_tag=[]
    for w in range(1,5):
        label=f'overworld-loading-w{w}'
        r=capture(label)
        prior=read_csv(r.stdout)
        require_rows(prior,{1:4683,2:3920,3:3605,4:1515}[w],ROOM_PROPERTY_FIELDS,label)
        validate_room_identities(prior,w)
        assert all(x['native_x']==x['reference_x'] and x['native_y']==x['reference_y'] and x['ref_pc']=='808088' for x in prior)
        keys='week identity stage steps wram_raw wram_outside_scratch player_oam_scratch sram vram cgram oam module submodule'.split()
        chain=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
        loaded=[x for x in chain if x['stage'].startswith('frame')]
        walking=[x for x in chain if x['stage'] in ('iris','walkout')]
        moving=[x for x in chain if x['stage']=='movement']
        tf=[x for x in chain if x['stage'] in ('edge','transition')]
        assert len(chain)==len(loaded)+len(walking)+len(moving)+len(tf)
        require_rows(tf,133 if w==1 else 0,ROOM_PROPERTY_FIELDS,label)
        if w==1:
            assert [(int(x['week']),int(x['identity']),x['stage'],int(x['module']),int(x['submodule'])) for x in tf]==[(1,i,stage,9,n) for i in range(1,8) for stage,n in [('edge',1)]+[('transition',min(6,j+2)) for j in range(18)]]
            assert all(int(x['steps'])>0 for x in tf)
        transition_frames.extend(tf)
        count={1:162,2:124,3:0,4:0}[w]
        require_rows(moving,7*count,ROOM_PROPERTY_FIELDS,label)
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
        require_rows(walking,238 if w<=2 else 0,ROOM_PROPERTY_FIELDS,label)
        if w<=2:
            assert [(int(x['week']),int(x['identity']),x['stage']) for x in walking]==[(w,i,stage) for i in range(1,8) for stage in ['iris']*18+['walkout']*16]
            for i in range(1,8):
                rr=[x for x in walking if int(x['identity'])==i]
                assert [(int(x['module']),int(x['submodule'])) for x in rr[17:]]==[(9,10)]*16+[(9,0)]
                assert all(int(x['module'])==16 and int(x['submodule']) in (0,1) for x in rr[:17])
            assert all(int(x['steps'])>0 for x in walking)
        iris_walkout.extend(walking)
        require_rows(loaded,21,ROOM_PROPERTY_FIELDS,label)
        assert [(int(x['week']),int(x['identity']),x['stage'],int(x['module']),int(x['submodule'])) for x in loaded]==[(w,i,f'frame{f}',m,n) for i in range(1,8) for f,(m,n) in enumerate(((8,1),(8,2),(16,0)))],(label,'fixture sequence')
        assert all(int(x['steps'])>0 for x in loaded)
        load_frames.extend(loaded)
        label=f'overworld-opening-stages-w{w}'
        r=capture(label)
        assert read_csv(r.stdout)==prior
        direct=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
        require_rows(direct,35,ROOM_PROPERTY_FIELDS,label)
        expected_stages=(('spc',8,1),('overlay',8,2),('overlay_upload',8,2),('screen',16,0),('screen_upload',16,0))
        assert [(int(x['week']),int(x['identity']),x['stage'],int(x['module']),int(x['submodule'])) for x in direct]==[(w,i,stage,m,n) for i in range(1,8) for stage,m,n in expected_stages]
        assert all(int(x['steps'])>0 for x in direct)
        opening_stages.extend(direct)
        label=f'overworld-transition-w{w}'
        r=capture(label)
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
        r=capture(label)
        st=read_csv(r.stdout)
        expected_scroll_transition={'rebuild':784,'initial':784,'initial_upload':784,'aux':128,'aux_upload0':128,'aux_finish':128,'aux_upload1':128,'map_gfx':98,'map_gfx_upload':98,'reload':768,'camera':14336,'scroll_rebuild':182,'scroll_initial':182,'scroll_initial_upload':182,'scroll_start':182,'scroll_start_upload':91,'scroll_run':5824,'scroll_run_upload':2912,'scroll_ease':1554,'scroll_ease_upload':758,'start':768,'ease':6528,'finalize':980}
        require_rows(st,38307,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        assert {stage:sum(x['stage']==stage for x in st) for stage in expected_scroll_transition}==expected_scroll_transition
        assert len({(x['screen'],x['stage'],x['fixture']) for x in st})==len(st)
        assert all(int(x['week'])==w and int(x['steps'])>0 for x in st)
        scroll_transition.extend(st)
        label=f'overworld-entrance-activation-w{w}'
        r=capture(label)
        ea=read_csv(r.stdout)
        expected_ea={'activate':22272,'terrain':300,'terrain_entrance':300,'door':96,'door_upload':32,'animation':816,'animation_upload':144}
        require_rows(ea,23960,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        assert {stage:sum(x['stage']==stage for x in ea) for stage in expected_ea}==expected_ea
        assert len({(x['screen'],x['stage'],x['fixture']) for x in ea})==len(ea)
        assert all(int(x['week'])==w and int(x['steps'])>0 for x in ea)
        assert f'TERRAIN_ACTIVATIONS,{w},'+str({1:60,2:70,3:74,4:75}[w]) in r.stderr.splitlines()
        entrance_activation.extend(ea)
        label=f'overworld-actor-w{w}'
        r=capture(label)
        ar=read_csv(r.stdout)
        require_rows(ar,12272,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        expected=[(stage,k,f) for stage,start in [('flute',0),('buzzblob_draw',0),('apple_idle',1)] for k in range(16) for f in range(start,256)]
        assert [(x['stage'],int(x['screen']),int(x['fixture'])) for x in ar]==expected
        assert all(int(x['week'])==w and int(x['steps'])>0 for x in ar)
        actors.extend(ar)
        label=f'overworld-custom-actor-w{w}'
        r=capture(label)
        ca=[dict(zip(('week','stage','cases','steps'),x.split(','),strict=True)) for x in r.stdout.splitlines()]
        assert [(int(x['week']),x['stage'],int(x['cases'])) for x in ca]==[(w,'prep36',4096),(w,'prep11',32768),(w,'active11',7168),(w,'chain11',2688)]
        assert all(int(x['steps'])>0 for x in ca)
        custom_actors.extend(ca)
        label=f'overworld-buzzblob-active-w{w}'
        r=capture(label)
        bb=read_csv(r.stdout)
        require_rows(bb,118784,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        stages=(('buzzblob_active',1024),('buzzblob_hit_timer',256),('buzzblob_combat',4096),('buzzblob_recoil',2048))
        assert [(x['stage'],int(x['screen']),int(x['fixture'])) for x in bb]==[(stage,k,f) for stage,n in stages for k in range(16) for f in range(n)]
        assert all(int(x['week'])==w and int(x['steps'])>0 for x in bb)
        assert r.stderr.splitlines()==['BUZZ_ACTIVE,512,9216,5120,5632,8544,512','BUZZ_COMBAT,4160,12480,18432']
        buzzblob.extend(bb)
        label=f'overworld-witch-idle-w{w}'
        r=capture(label)
        wi=read_csv(r.stdout)
        require_rows(wi,131072,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        assert [(x['stage'],int(x['screen']),int(x['fixture'])) for x in wi]==[(stage,k,f) for stage in ('witch_idle','witch_boundary') for k in range(16) for f in range(4096)]
        assert all(int(x['week'])==w and int(x['steps'])>0 for x in wi)
        assert r.stderr.splitlines()==[f'WITCH_IDLE,{boundary},3840,192,9216,32896,8192' for boundary in (0,1)]
        witch_idle.extend(wi)
        label=f'weather-route-chain-w{w}'
        r=capture(label)
        wr=[dict(zip(('week','stage','legs','calls','steps','uploads','upload_steps'),x.split(','),strict=True)) for x in r.stdout.splitlines()]
        assert len(wr)==1
        assert (int(wr[0]['week']),wr[0]['stage'],int(wr[0]['legs']),int(wr[0]['calls']),int(wr[0]['uploads']))==(w,'route_chain36',128,24672,16)
        assert int(wr[0]['steps'])>0 and int(wr[0]['upload_steps'])>0
        weather_routes.extend(wr)
        label=f'overworld-ledge-hop-w{w}'
        r=capture(label)
        assert r.stdout.strip()==f'week={w} cases=19968 landings=512 steps=3268228' and not r.stderr
        ledge_hops.append(dict(week=w,calls=19968,landings=512,steps=3268228))
        label=f'overworld-oam-prep-w{w}'
        r=capture(label)
        assert r.stdout.strip()==f'week={w} cases=16384 clipped=8064 killed=3024 steps=752448' and not r.stderr
        oam_prep.append(dict(week=w,cases=16384,clipped=8064,killed=3024,steps=752448))
        label=f'overworld-crab-active-w{w}'
        r=capture(label)
        rows=read_csv(r.stdout)
        require_rows(rows,16384,("wram_outside_scratch","sram","vram","cgram","oam"),label)
        assert [(int(x['week']),int(x['screen']),x['stage'],int(x['fixture'])) for x in rows]==[(w,k,'crab_active',f) for k in range(16) for f in range(1024)]
        assert sum(int(x['steps']) for x in rows)==9574816 and r.stderr.strip()=='CRAB_ACTIVE,256,8256,8192,6144,7680'
        crabs.extend(rows)
        label=f'overworld-palette-rows-w{w}'
        r=capture(label)
        assert r.stdout.strip()==f'week={w} cases=8192 steps=1781760' and not r.stderr
        palette_rows.append(dict(week=w,cases=8192,steps=1781760))
        label=f'overworld-vertical-hop-w{w}'
        r=capture(label)
        assert r.stdout.strip()==f'week={w} cases=50208 landings=1536 wet_landings=1024 steps=15154048' and not r.stderr
        vertical_hops.append(dict(week=w,calls=50208,landings=1536,wet_landings=1024,steps=15154048))
        label=f'overworld-swimming-w{w}'
        r=capture(label)
        assert r.stdout.strip()==f'week={w} cases=16384 moved=3176 steps=10600640' and not r.stderr
        swimming.append(dict(week=w,calls=16384,moved=3176,steps=10600640))
        label=f'overworld-waterfall-w{w}'
        r=capture(label)
        rows=read_csv(r.stdout)
        require_rows(rows,17728,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        assert [(int(x['week']),int(x['screen']),x['stage'],int(x['fixture'])) for x in rows]==([(w,k,'waterfall',f) for k in range(16) for f in range(512)]+[(w,k,stage,v*256+f) for stage in ('waterfall_splash','waterfall_dispatch') for k in range(6) for v in range(3) for f in range(256)]+[(w,tr,'waterfall_trigger',f) for tr in range(5) for f in range(64)])
        assert sum(int(x['steps']) for x in rows)==2055918 and r.stderr.strip()=='WATERFALL,2048,64\nWATERFALL_SPLASH,4560,4656\nWATERFALL_TRIGGER,125'
        waterfalls.extend(rows)
        label=f'overworld-room-actor-prep-w{w}'
        r=capture(label)
        rows=read_csv(r.stdout)
        require_rows(rows,6400,('wram_non_scratch','sram','vram','cgram','oam','spawn_scratch'),label)
        assert [(int(x['week']),x['type'],int(x['slot']),int(x['selector']),int(x['flag']),int(x['fixture'])) for x in rows]==[(w,t,k,sel,flag,f) for t,n in [('E3',4),('BB',13),('EB',8)] for k in range(16) for sel in range(n) for flag in range(2) for f in range(8)]
        assert sum(int(x['created']) for x in rows)==1280 and sum(int(x['alive']) for x in rows)==5312
        assert sum(int(x['steps']) for x in rows)==1096096 and not r.stderr
        room_actor_prep.extend(rows)
        for kind,stage_list,fixtures,summary,dest in (
            ('fairy-movement', ['fairy_movement']*1024, 1024, 'FAIRY_MOVEMENT,12128,16320,3072', fairy_movement),
            ('fairy-active', ['fairy_active']*1024+['gift_clerk']*1024, 2048, 'FAIRY_ACTIVE,6064,8192,1536,160,16384,8192,16384,1536', fairy_active)):
            label=f'overworld-{kind}-w{w}'
            r=capture(label)
            rows=read_csv(r.stdout)
            require_rows(rows,16*fixtures,('wram_outside_scratch','sram','vram','cgram','oam'),label)
            assert [(int(x['week']),int(x['screen']),x['stage'],int(x['fixture'])) for x in rows]==[(w,k,stage_list[f],f) for k in range(16) for f in range(fixtures)]
            assert all(int(x['steps'])>0 for x in rows) and r.stderr.strip()==summary
            dest.extend(rows)
        label=f'overworld-cached-exit-w{w}'
        r=capture(label)
        rows=read_csv(r.stdout)
        require_rows(rows,5888,('wram_outside_stack','vram','cgram','oam'),label)
        assert [(int(x['week']),int(x['exit_index']),int(x['room'],16),int(x['fixture']),int(x['screen'],16)) for x in rows]==[(w,i,0x62+i,f,(f>>1)&63) for i in range(46) for f in range(128)]
        assert all(int(x['steps'])>0 for x in rows) and not r.stderr
        cached_exits.extend(rows)
        label=f'overworld-water-drop-recoil-w{w}'
        r=capture(label)
        assert r.stdout.strip()==f'week={w} cases=17680 landings=512 wet_landings=512 steps=5425152' and not r.stderr
        water_drop.append(dict(week=w,calls=17680,landings=512,wet_landings=512,steps=5425152))
        label=f'overworld-potion-prep-w{w}'
        r=capture(label)
        rows=read_csv(r.stdout)
        require_rows(rows,4096,('wram_non_scratch','sram','vram','cgram','oam','spawn_scratch'),label)
        assert [(int(x['week']),x['type'],int(x['slot']),int(x['selector']),int(x['flag']),int(x['fixture'])) for x in rows]==[(w,'E9',k,sel,flag,f) for k in range(16) for sel in range(4) for flag in range(2) for f in range(32)]
        assert all(int(x['alive'])==1 and int(x['created'])==(3 if int(x['fixture'])&24==24 else 4) for x in rows)
        assert sum(int(x['steps']) for x in rows)==2936320 and not r.stderr
        potion_preps.extend(rows)
        label=f'overworld-potion-active-w{w}'
        r=capture(label)
        assert r.stdout.strip()==f'week={w} cases=36864 active=16384 rollbacks=4608 heals=1152 steps=11070144' and not r.stderr
        potion_active.append(dict(week=w,cases=36864,active=16384,rollbacks=4608,heals=1152,steps=11070144))
        label=f'overworld-armos-active-w{w}'
        r=capture(label)
        rows=read_csv(r.stdout)
        require_rows(rows,32768,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        assert [(int(x['week']),int(x['screen']),x['stage'],int(x['fixture'])) for x in rows]==[(w,k,'armos_active',f) for k in range(16) for f in range(2048)]
        assert sum(int(x['steps']) for x in rows)==14491008 and r.stderr.strip()=='ARMOS_ACTIVE,192,4704,960,13824,4032,3008,272'
        armos.extend(rows)
        label=f'overworld-octorok-prep-w{w}'
        r=capture(label)
        rows=read_csv(r.stdout)
        assert [(int(x['week']),int(x['slot']),int(x['type']),int(x['world'])) for x in rows]==[(w,k,ty,world) for k in range(16) for ty in (8,10) for world in range(2)]
        assert all(int(x['calls'])==256 and int(x['rng_changes'])==256 and int(x['steps'])>0 for x in rows) and not r.stderr
        octorok_prep.extend(rows)
        label=f'overworld-octorok-active-w{w}'
        r=capture(label)
        rows=read_csv(r.stdout)
        require_rows(rows,98304,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        assert [(int(x['week']),int(x['screen']),x['stage'],int(x['fixture'])) for x in rows]==[(w,k,'octorok_active',f+ty*2048) for k in range(16) for ty in (8,10,12) for f in range(2048)]
        assert all(int(x['steps'])>0 for x in rows) and sum(int(x['steps']) for x in rows)==44524544
        assert r.stderr.strip()=='OCTOROK_ACTIVE,1536,27296,4096,38912,21504,3072,3200,16384'
        octorok_active.extend(rows)
        label=f'overworld-no-prize-death-w{w}'
        r=capture(label)
        rows=read_csv(r.stdout)
        require_rows(rows,32768,('wram_outside_scratch','sram','vram','cgram','oam'),label)
        assert [(int(x['week']),int(x['screen']),x['stage'],int(x['fixture'])) for x in rows]==[(w,k,'no_prize_death',f) for k in range(16) for f in range(2048)]
        assert all(int(x['steps'])>0 for x in rows) and sum(int(x['steps']) for x in rows)==1114112
        assert r.stderr.strip()=='NO_PRIZE_DEATH,3584'
        no_prize_death.extend(rows)
        label=f'overworld-intraroom-stairs-w{w}'
        r=capture(label)
        assert not r.stderr
        row=dict(field.split('=') for field in r.stdout.strip().split())
        chains={1:120,2:216,3:336,4:264}[w]
        assert row == dict(week=str(w),chains=str(chains),calls=str(chains*59),
                           plane_changes=str(chains//2),steps=str({1:2773240,2:4991832,3:7765072,4:6101128}[w]),
                           pit_cases="65536",pit_harm=str({1:3,2:6,3:13,4:17}[w]),
                           pit_steps=str({1:1114088,2:2097059,3:4390483,4:5700901}[w]))
        intraroom_stairs.append(row)
        label=f'overworld-spiral-stairs-w{w}'
        r=capture(label)
        assert not r.stderr
        rows=read_csv(r.stdout)
        assert len(rows)=={1:8,2:24,3:20,4:32}[w]
        assert len({x['room'] for x in rows})=={1:4,2:12,3:10,4:13}[w]
        assert all(int(x['week'])==w and int(x['stage_mask'])==0xfffff and int(x['calls']) in (206,210) and x['destination']!=x['room'] for x in rows)
        assert len({(x['room'],x['slot'],x['follower']) for x in rows})==len(rows)
        assert {(x['room'],x['slot'],x['destination']) for x in rows if x['follower']=='0'}=={(x['room'],x['slot'],x['destination']) for x in rows if x['follower']=='6'}
        assert sum(int(x['steps']) for x in rows)=={1:5520962,2:16758100,3:13922864,4:22322922}[w]
        spiral_stairs.extend(rows)
        label=f'overworld-locked-door-w{w}'
        r=capture(label)
        expected=(
            'week=1 small=16 big=2 stair=0 opened=576 refused=576 denied_dialogues=32 frames=9216 missing=1 instructions=698368',
            'week=2 small=11 big=2 stair=1 opened=448 refused=448 denied_dialogues=32 frames=7168 missing=0 instructions=655488',
            'week=3 small=14 big=1 stair=1 opened=512 refused=512 denied_dialogues=16 frames=8192 missing=0 instructions=738720',
            'week=4 small=12 big=2 stair=1 opened=480 refused=480 denied_dialogues=32 frames=7680 missing=0 instructions=638688',
        )
        assert r.stdout.strip()==expected[w-1] and not r.stderr
        locked_doors.append(dict((k,int(v)) for k,v in (part.split('=') for part in r.stdout.split())))
        label=f'overworld-interroom-stairs-w{w}'
        r=capture(label)
        assert not r.stderr
        rows=read_csv(r.stdout)
        expected=[] if w==1 else [(77,0,0,93,170,57),(77,0,6,93,170,57),(93,0,0,77,176,56),(93,0,6,77,176,56)]
        assert [(int(x['room']),int(x['slot']),int(x['follower']),int(x['destination']),int(x['calls']),int(x['type'])) for x in rows]==expected
        assert all(int(x['week'])==w and int(x['stage_mask'])==0x7ffff for x in rows)
        assert sum(int(x['steps']) for x in rows)=={1:0,2:2667052,3:2669820,4:2668812}[w]
        interroom_stairs.extend(rows)
        label=f'overworld-falling-transition-w{w}'
        r=capture(label)
        assert not r.stderr
        rows=read_csv(r.stdout)
        assert all(int(x['week'])==w and 0<=int(x['room'])<144 and 0<=int(x['destination'])<144 and 0<int(x['pos'])<8192 for x in rows)
        assert len({(x['room'],x['follower'],x['palace'],x['health']) for x in rows})==len(rows)
        groups={}
        for row in rows:
            key=(row['room'],row['pos'],row['destination'],row['stage_mask'])
            groups.setdefault(key,set()).add((int(row['follower']),int(row['palace']),int(row['health'])))
        for key, identities in groups.items():
            mask=int(key[3]); assert mask in (3,0x3ffff)
            assert identities=={(f,p,h) for f in (0,6,13) for p in (0,6,12) for h in ((0,16) if mask==3 else (16,))}
            if mask==3: assert key[0]==key[2]
        recover=[x for x in rows if int(x['stage_mask'])==3]
        falls=[x for x in rows if int(x['stage_mask'])==0x3ffff]
        assert len(recover)=={1:54,2:90,3:234,4:306}[w]
        assert len(falls)=={1:0,2:63,3:72,4:18}[w]
        assert all(int(x['calls'])==7 for x in recover)
        assert sum(int(x['calls']) for x in falls)=={1:0,2:6975,3:7956,4:2052}[w]
        assert sum(int(x['steps']) for x in rows)=={1:25893,2:43060062,3:49247742,4:12354285}[w]
        falling_transitions.extend(rows)
        label=f'overworld-room-puzzle-w{w}'
        r=capture(label)
        expected=(
            'week=1 torch_doors=1 switch_chests=1 torch_chests=0 cases=4352 reveals=544 shutter_changes=544 empty=0 plates=1 plate_attempts=16 plate_calls=64 boss_rooms=14 boss_cases=4032 boss_open=1792 steps=455466',
            'week=2 torch_doors=0 switch_chests=1 torch_chests=2 cases=6528 reveals=2464 shutter_changes=0 empty=0 plates=0 plate_attempts=0 plate_calls=0 boss_rooms=3 boss_cases=864 boss_open=384 steps=831616',
            'week=3 torch_doors=0 switch_chests=0 torch_chests=0 cases=0 reveals=0 shutter_changes=0 empty=0 plates=0 plate_attempts=0 plate_calls=0 boss_rooms=2 boss_cases=576 boss_open=256 steps=20928',
            'week=4 torch_doors=1 switch_chests=0 torch_chests=2 cases=5568 reveals=960 shutter_changes=544 empty=1 plates=0 plate_attempts=0 plate_calls=0 boss_rooms=5 boss_cases=1440 boss_open=640 steps=596192',
        )
        assert r.stdout.strip()==expected[w-1] and not r.stderr
        room_puzzles.append(dict((k,int(v)) for k,v in (part.split('=') for part in r.stdout.split())))
        label=f'overworld-sword-door-w{w}'
        r=capture(label)
        expected=(
            'week=1 placements=75 curtains=0 cases=14400 uploads=4800 curtain_cuts=0 steps=1730256',
            'week=2 placements=72 curtains=224 cases=56832 uploads=18944 curtain_cuts=14336 steps=8199888',
            'week=3 placements=100 curtains=24 cases=23808 uploads=7936 curtain_cuts=1536 steps=3009856',
            'week=4 placements=86 curtains=24 cases=21120 uploads=7040 curtain_cuts=1536 steps=2686640',
        )
        assert r.stdout.strip()==expected[w-1] and not r.stderr
        sword_doors.append(dict((k,int(v)) for k,v in (part.split('=') for part in r.stdout.split())))
        label=f'overworld-boss-return-w{w}'
        r=capture(label)
        assert not r.stderr
        expected=(16,24,40,48)[w-1]
        instructions=(15717384,18335460,22142260,18865232)[w-1]
        loads=(48,48,48,24)[w-1]
        in_place=8 if w==4 else 0
        assert r.stdout.strip()==f'week={w} chains={expected} ticks={expected*100} loads={loads} in_place={in_place} instructions={instructions}'
        boss_returns.append(dict(week=w,chains=expected,ticks=expected*100,loads=loads,in_place=in_place,instructions=instructions))
        label=f'overworld-floor-hud-w{w}'
        r=capture(label)
        assert r.stdout.strip()==f'week={w} cases=45056 chains=64 uploads=128 instructions=1776816' and not r.stderr
        floor_hud.append(dict((k,int(v)) for k,v in (part.split('=') for part in r.stdout.split())))
        label=f'overworld-boss-prize-tag-w{w}'
        r=capture(label)
        expected=(
            'week=1 rooms=14 cases=15680 owned=3584 spawned=4032 full=4032 undefeated=4032 instructions=21165004',
            'week=2 rooms=3 cases=3360 owned=768 spawned=864 full=864 undefeated=864 instructions=4535358',
            'week=3 rooms=5 cases=5600 owned=1280 spawned=1440 full=1440 undefeated=1440 instructions=7558930',
            'week=4 rooms=5 cases=5600 owned=1280 spawned=1440 full=1440 undefeated=1440 instructions=7558930',
        )
        assert r.stdout.strip()==expected[w-1] and not r.stderr
        boss_prize_tag.append(dict((k,int(v)) for k,v in (part.split('=') for part in r.stdout.split())))
        if w==3:
            label=f'overworld-extended-w{w}'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            xc=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            require_rows(xc,833,ROOM_PROPERTY_FIELDS,label)
            xm=[dict(zip(mk,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_MOVE,')]
            assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in xm]==[(3,i,f) for i in range(1,8) for f in range(82)]
            assert all(int(x['stripe']) in (0,1) for x in xm)
            for i in range(1,8):
                baseline=[x for x in chain if int(x['identity'])==i]
                candidate=[x for x in xc if int(x['identity'])==i]
                assert candidate[:len(baseline)]==baseline
                extra=candidate[len(baseline):]
                expected_extra=[('iris3',16,1)]*17+[('iris3',9,10)]+[('walk3',9,10)]*15+[('walk3',9,0)]+[('movement3',9,0)]*82
                assert [(x['stage'],int(x['module']),int(x['submodule'])) for x in extra]==expected_extra
                assert all(int(x['week'])==3 and int(x['steps'])>0 for x in extra)
                week3_frames.extend(extra)
                mi=[x for x in xm if int(x['identity'])==i]
                assert all((a['x'],a['y'],a['scroll_x'],a['scroll_y'])==(b['prev_x'],b['prev_y'],b['prev_scroll_x'],b['prev_scroll_y']) for a,b in zip(mi,mi[1:]))
                assert {1,2,4,8}<={int(x['applied']) for x in mi}
                assert any(x['prev_x']!=x['x'] for x in mi) and any(x['prev_y']!=x['y'] for x in mi)
                week3_positions.extend(mi)
        if w in (1,2,4):
            label=f'overworld-extended-w{w}'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            xc=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            require_rows(xc,{1:1561,2:1393,4:1099}[w],ROOM_PROPERTY_FIELDS,label)
            xm=[dict(zip(mk,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_MOVE,')]
            assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in xm]==[(w,i,f) for i in range(1,8) for f in range(82 if w==4 else 162)]
            assert all(int(x['stripe']) in (0,1) for x in xm)
            for i in range(1,8):
                baseline=[x for x in chain if int(x['identity'])==i]
                candidate=[x for x in xc if int(x['identity'])==i]
                assert candidate[:len(baseline)]==baseline
                extra=candidate[len(baseline):]
                expected_extra={1:[('transition',9,6)]*5,2:[('movement',9,0)]*38,4:[('iris4',16,1)]*17+[('iris4',9,9)]+[('door4',9,9)]*17+[('door4',9,10)]+[('walk4',9,10)]*35+[('walk4',9,0)]+[('movement4',9,0)]*82}[w]
                assert [(x['stage'],int(x['module']),int(x['submodule'])) for x in extra]==expected_extra
                assert all(int(x['steps'])>0 for x in extra)
                extended_frames.extend(extra)
                mi=[x for x in xm if int(x['identity'])==i]
                old=[x for x in mp if int(x['identity'])==i]
                assert mi[:len(old)]==old
                assert all((a['x'],a['y'],a['scroll_x'],a['scroll_y'])==(b['prev_x'],b['prev_y'],b['prev_scroll_x'],b['prev_scroll_y']) for a,b in zip(mi,mi[1:]))
                assert {1,2,4,8}<={int(x['applied']) for x in mi}
                extended_positions.extend(mi[len(old):])
        if w==1:
            label='overworld-weather-crossing-w1'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            cross=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            require_rows(cross,2254,ROOM_PROPERTY_FIELDS,label)
            ck='week identity frame input prev_x prev_y x y'.split()
            cm=[dict(zip(ck,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CROSS_MOVE,')]
            assert [(int(x['week']),int(x['identity']),int(x['frame']),int(x['input'])) for x in cm]==[(1,i,f,128 if f<32 else 16 if f<52 else 64) for i in range(1,8) for f in range(72)]
            for i in range(1,8):
                before=[x for x in xc if int(x['identity'])==i]
                after=[x for x in cross if int(x['identity'])==i]
                assert after[:len(before)]==before
                extra=after[len(before):]
                assert [(x['stage'],int(x['module']),int(x['submodule'])) for x in extra]==[('transition',9,6)]*9+[('transition',9,7)]*9+[('transition',9,8)]*8+[('transition',9,0)]*73
                assert all(int(x['week'])==1 and int(x['steps'])>0 for x in extra)
                weather_crossing.extend(extra)
                mi=[x for x in cm if int(x['identity'])==i]
                assert all((a['x'],a['y'])==(b['prev_x'],b['prev_y']) for a,b in zip(mi,mi[1:]))
                assert sum((x['prev_x'],x['prev_y'])!=(x['x'],x['y']) for x in mi)==35
                assert any(x['prev_x']!=x['x'] for x in mi) and any(x['prev_y']!=x['y'] for x in mi)
                crossing_positions.extend(mi)
            label='overworld-ledge-crossing-w1'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            lc=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            require_rows(lc,2625,ROOM_PROPERTY_FIELDS,label)
            lm=[dict(zip(ck,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CROSS_MOVE,')]
            ls=[dict(zip('week identity frame handler auxiliary x y z'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_LEDGE,')]
            assert [(int(x['week']),int(x['identity']),int(x['frame']),int(x['handler']),int(x['auxiliary'])) for x in ls]==[(1,i,f,13 if f<154 else 0,2 if f<154 else 0) for i in range(1,8) for f in range(122,175)]
            assert [(int(x['week']),int(x['identity']),int(x['frame']),int(x['input'])) for x in lm]==[(1,i,f,128 if f<32 else 16 if f<52 else 64) for i in range(1,8) for f in range(125)]
            for i in range(1,8):
                before=[x for x in cross if int(x['identity'])==i]
                after=[x for x in lc if int(x['identity'])==i]
                assert after[:len(before)]==before
                extra=after[len(before):]
                assert len(extra)==53 and all(x['stage']=='transition' and int(x['module'])==9 and int(x['submodule'])==0 and int(x['steps'])>0 for x in extra)
                ledge_crossing.extend(extra)
                old=[x for x in cm if int(x['identity'])==i]
                new=[x for x in lm if int(x['identity'])==i]
                assert new[:len(old)]==old and all((a['x'],a['y'])==(b['prev_x'],b['prev_y']) for a,b in zip(new,new[1:]))
                states=[x for x in ls if int(x['identity'])==i]
                assert [(x['x'],x['y']) for x in states]==[(x['x'],x['y']) for x in new[72:]]
                assert int(states[1]['z'])>0 and int(states[31]['z'])<int(states[15]['z']) and int(states[32]['z'])==65535
                assert int(states[32]['x'])<int(states[0]['x']) and int(states[32]['y'])<int(states[0]['y'])
                ledge_states.extend(states)
            label='overworld-exploration-w1'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            ec=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            require_rows(ec,9100,ROOM_PROPERTY_FIELDS,label)
            em=[dict(zip(ck,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CROSS_MOVE,')]
            es=[dict(zip('week identity frame input screen module submodule handler x y'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_EXPLORE,')]
            assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in es]==[(1,i,f) for i in range(1,8) for f in range(175,1100)]
            assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in em]==[(1,i,f) for i in range(1,8) for f in range(1050)]
            for i in range(1,8):
                before=[x for x in lc if int(x['identity'])==i]
                after=[x for x in ec if int(x['identity'])==i]
                assert after[:len(before)]==before
                extra=after[len(before):]
                assert len(extra)==925 and all(x['stage']=='transition' and int(x['module'])==9 and int(x['steps'])>0 for x in extra)
                exploration.extend(extra)
                old=[x for x in lm if int(x['identity'])==i]
                new=[x for x in em if int(x['identity'])==i]
                assert new[:len(old)]==old and all((a['x'],a['y'])==(b['prev_x'],b['prev_y']) for a,b in zip(new,new[1:]))
                states=[x for x in es if int(x['identity'])==i]
                assert [(x['input'],x['x'],x['y']) for x in states]==[(x['input'],x['x'],x['y']) for x in new[125:]]
                assert [int(x['input']) for x in states]==[32 if f<275 else 128 if f<375 else 16 if f<450 else 64 if f<500 else 32 if f<750 else 64 for f in range(175,1100)]
                assert [(int(x['screen']),int(x['module']),int(x['submodule']),int(x['handler'])) for x in states]==[(22 if f<907 else 21,9,0 if f<907 or f>=957 else f-906 if f<912 else 6 if f<944 else 7 if f<953 else 8,0) for f in range(175,1100)]
                assert sum((x['prev_x'],x['prev_y'])!=(x['x'],x['y']) for x in new[125:])>=442
                assert sum((x['prev_x'],x['prev_y'])!=(x['x'],x['y']) for x in new[907:])>0
                exploration_states.extend(states)
            label='overworld-extended-exploration-w1'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            xc=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            require_rows(xc,16800,ROOM_PROPERTY_FIELDS,label)
            xm=[dict(zip(ck,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CROSS_MOVE,')]
            xs=[dict(zip('week identity frame input screen module submodule handler x y'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_EXPLORE,')]
            assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in xs]==[(1,i,f) for i in range(1,8) for f in range(175,2200)]
            assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in xm]==[(1,i,f) for i in range(1,8) for f in range(2150)]
            for i in range(1,8):
                before=[x for x in ec if int(x['identity'])==i]
                after=[x for x in xc if int(x['identity'])==i]
                assert after[:len(before)]==before
                extra=after[len(before):]
                assert len(extra)==1100 and all(x['stage']=='transition' and int(x['module'])==9 and int(x['steps'])>0 for x in extra)
                extended_exploration.extend(extra)
                old=[x for x in em if int(x['identity'])==i]
                new=[x for x in xm if int(x['identity'])==i]
                assert new[:len(old)]==old and all((a['x'],a['y'])==(b['prev_x'],b['prev_y']) for a,b in zip(new,new[1:]))
                states=[x for x in xs if int(x['identity'])==i]
                assert states[:925]==[x for x in es if int(x['identity'])==i]
                states=states[925:]
                assert [(x['input'],x['x'],x['y']) for x in states]==[(x['input'],x['x'],x['y']) for x in new[1050:]]
                assert [int(x['input']) for x in states]==[32 if f<1400 else 64 if f<1700 else 128 if f<2000 else 16 for f in range(1100,2200)]
                assert [int(x['screen']) for x in states]==[21 if f<1162 or f>=2014 else 29 for f in range(1100,2200)]
                assert all(int(x['module'])==9 for x in states)
                assert [(int(x['frame']),int(x['screen'])) for x in states if x['submodule']=='1']==[(1162,29),(2014,21)]
                assert all(x['submodule']=='0' for x in states[1215-1100:2014-1100]+states[2064-1100:])
                assert all(any(x['submodule']==str(n) for x in states[a-1100:b-1100]) for a,b in [(1162,1215),(2014,2064)] for n in range(1,9))
                assert sum((x['prev_x'],x['prev_y'])!=(x['x'],x['y']) for x in new[2064-50:])>0
                extended_exploration_states.extend(states)
            label='overworld-waterfall-crossing-w1'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            wc=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            require_rows(wc,18900,ROOM_PROPERTY_FIELDS,label)
            wm=[dict(zip(ck,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CROSS_MOVE,')]
            we=[dict(zip('week identity frame input screen module submodule handler x y'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_EXPLORE,')]
            ww=[dict(zip('week identity frame handler auxiliary wet flag2b8 flippers'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_WATER,')]
            assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in wm]==[(1,i,f) for i in range(1,8) for f in range(2450)]
            assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in we]==[(1,i,f) for i in range(1,8) for f in range(175,2500)]
            assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in ww]==[(1,i,f) for i in range(1,8) for f in range(2200,2500)]
            for i in range(1,8):
                before=[x for x in xc if int(x['identity'])==i]
                after=[x for x in wc if int(x['identity'])==i]
                assert after[:len(before)]==before
                extra=after[len(before):]
                assert len(extra)==300 and all(x['stage']=='transition' and int(x['module'])==9 and int(x['steps'])>0 for x in extra)
                waterfall_crossing.extend(extra)
                old=[x for x in xm if int(x['identity'])==i]
                new=[x for x in wm if int(x['identity'])==i]
                assert new[:len(old)]==old and all((a['x'],a['y'])==(b['prev_x'],b['prev_y']) for a,b in zip(new,new[1:]))
                states=[x for x in we if int(x['identity'])==i]
                assert states[:2025]==[x for x in xs if int(x['identity'])==i]
                states=states[2025:]
                wet=[x for x in ww if int(x['identity'])==i]
                assert [(int(x['handler']),int(x['auxiliary']),int(x['wet']),int(x['flag2b8'])) for x in wet]==[(0,0,0,0) if f<2286 else (6,2,1,0) if f<2314 else (4,0,1,2) for f in range(2200,2500)]
                assert all(int(x['flippers'])!=0 for x in wet)
                assert [(x['input'],x['x'],x['y']) for x in states]==[(x['input'],x['x'],x['y']) for x in new[2150:]]
                assert [int(x['input']) for x in states]==[16 if f<2315 else 64 for f in range(2200,2500)]
                assert all(x['screen']=='21' and x['module']=='9' and x['submodule']=='0' for x in states)
                assert [x['handler'] for x in states]==[x['handler'] for x in wet]
                assert (int(states[114]['x']),int(states[114]['y']),int(states[-1]['x']),int(states[-1]['y']))==(2976,1152,2821,1152)
                moved=sum((x['prev_x'],x['prev_y'])!=(x['x'],x['y']) for x in new[2315-50:])
                assert moved==155
                waterfall_moves+=moved
                waterfall_states.extend(wet)
            label='overworld-shore-entry-w1'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            sc=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            require_rows(sc,20888,ROOM_PROPERTY_FIELDS,label)
            sm=[dict(zip(ck,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CROSS_MOVE,')]
            se=[dict(zip('week identity frame input screen module submodule handler x y'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_EXPLORE,')]
            sw=[dict(zip('week identity frame handler auxiliary wet flag2b8 flippers'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_WATER,')]
            ss=[dict(zip('week identity frame handler wet indoors room room2 entrance screen'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_SHORE,')]
            for a,start,end in [(sm,0,2734),(se,175,2784),(sw,2200,2784),(ss,2500,2784)]:
                assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in a]==[(1,i,f) for i in range(1,8) for f in range(start,end)]
            for i in range(1,8):
                before=[x for x in wc if int(x['identity'])==i]
                after=[x for x in sc if int(x['identity'])==i]
                assert after[:len(before)]==before
                extra=after[len(before):]
                assert len(extra)==284 and all(x['stage']=='transition' and int(x['steps'])>0 for x in extra)
                shore_frames.extend(extra)
                old=[x for x in wm if int(x['identity'])==i]
                new=[x for x in sm if int(x['identity'])==i]
                assert new[:len(old)]==old and all((a['x'],a['y'])==(b['prev_x'],b['prev_y']) for a,b in zip(new,new[1:]))
                states=[x for x in se if int(x['identity'])==i]
                assert states[:2325]==[x for x in we if int(x['identity'])==i]
                states=states[2325:]
                assert [(x['input'],x['x'],x['y']) for x in states]==[(x['input'],x['x'],x['y']) for x in new[2450:]]
                assert [int(x['input']) for x in states]==[128 if f<2600 else 16 for f in range(2500,2784)]
                assert [(int(x['module']),int(x['submodule'])) for x in states]==[(9,0) if f<2763 else (15,0) if f==2763 else (15,1) if f<2781 else (6,0) if f==2781 else (7,15) for f in range(2500,2784)]
                wet=[x for x in sw if int(x['identity'])==i]
                assert wet[:300]==[x for x in ww if int(x['identity'])==i]
                shore=[x for x in ss if int(x['identity'])==i]
                assert [(int(x['handler']),int(x['wet']),int(x['indoors']),int(x['room']),int(x['room2']),int(x['entrance']),int(x['screen'])) for x in shore]==[(4,1,0,97,97,4,21) if f<2754 else (0,0,0,97,97,4 if f<2763 else 35,21) if f<2782 else (0,0,1,101,101,35,0) for f in range(2500,2784)]
                assert (int(states[-1]['x']),int(states[-1]['y']))==(2680,3544)
                shore_states.extend(shore)
            label='overworld-cave-roundtrip-w1'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            cc=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            require_rows(cc,22295,ROOM_PROPERTY_FIELDS,label)
            cm=[dict(zip(ck,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CROSS_MOVE,')]
            ce=[dict(zip('week identity frame input screen module submodule handler x y'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_EXPLORE,')]
            cw=[dict(zip('week identity frame handler auxiliary wet flag2b8 flippers'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_WATER,')]
            cs=[dict(zip('week identity frame handler wet indoors room room2 entrance screen'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_SHORE,')]
            for a,start,end in [(cm,0,2935),(ce,175,2985),(cw,2200,2985),(cs,2500,2985)]:
                assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in a]==[(1,i,f) for i in range(1,8) for f in range(start,end)]
            for i in range(1,8):
                before=[x for x in sc if int(x['identity'])==i]
                after=[x for x in cc if int(x['identity'])==i]
                assert after[:len(before)]==before
                extra=after[len(before):]
                assert len(extra)==201 and all(x['stage']=='transition' and int(x['steps'])>0 for x in extra)
                cave_frames.extend(extra)
                old=[x for x in sm if int(x['identity'])==i]
                new=[x for x in cm if int(x['identity'])==i]
                assert new[:len(old)]==old and all((a['x'],a['y'])==(b['prev_x'],b['prev_y']) for a,b in zip(new,new[1:]))
                states=[x for x in ce if int(x['identity'])==i]
                assert states[:2609]==[x for x in se if int(x['identity'])==i]
                states=states[2609:]
                assert [(x['input'],x['x'],x['y']) for x in states]==[(x['input'],x['x'],x['y']) for x in new[2734:]]
                assert [int(x['input']) for x in states]==[16 if f<2860 else 32 for f in range(2784,2985)]
                def phase(f):
                    if f<2800:return (0,7,15,0)
                    if f<2928:return (0,7,0,0)
                    if f<2946:return (0,15,int(f>2928),0)
                    if f<2947:return (0,8,0,0)
                    if f<2949:return (21,8,f-2946,0)
                    if f<2967:return (21,16,int(f>2949),0)
                    if f<2983:return (21,9,10,0)
                    return (21,9,0,6 if f==2984 else 0)
                assert [(int(x['screen']),int(x['module']),int(x['submodule']),int(x['handler'])) for x in states]==[phase(f) for f in range(2784,2985)]
                wet=[x for x in cw if int(x['identity'])==i]
                assert wet[:584]==[x for x in sw if int(x['identity'])==i]
                shore=[x for x in cs if int(x['identity'])==i]
                assert shore[:284]==[x for x in ss if int(x['identity'])==i]
                assert (int(states[16]['x']),int(states[16]['y']))==(2680,3544)
                assert (int(states[76]['x']),int(states[76]['y']))==(2680,3454)
                assert (int(states[144]['x']),int(states[144]['y']))==(2680,3572)
                assert (int(states[-2]['x']),int(states[-2]['y']))==(2880,1066)
                assert shore[-2]['indoors']=='0' and shore[-2]['screen']=='21' and shore[-2]['handler']=='0'
                assert shore[-1]['wet']=='1' and shore[-1]['handler']=='6'
                cave_states.extend(states)
                cave_exits+=1
            label='overworld-water-drop-w1'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            dc=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            require_rows(dc,26950,ROOM_PROPERTY_FIELDS,label)
            dm=[dict(zip(ck,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CROSS_MOVE,')]
            de=[dict(zip('week identity frame input screen module submodule handler x y'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_EXPLORE,')]
            dw=[dict(zip('week identity frame handler auxiliary wet flag2b8 flippers'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_WATER,')]
            ds=[dict(zip('week identity frame handler wet indoors room room2 entrance screen'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_SHORE,')]
            for a,start,end in [(dm,0,3600),(de,175,3650),(dw,2200,3650),(ds,2500,3650)]:
                assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in a]==[(1,i,f) for i in range(1,8) for f in range(start,end)]
            for i in range(1,8):
                before=[x for x in cc if int(x['identity'])==i]
                after=[x for x in dc if int(x['identity'])==i]
                assert after[:len(before)]==before
                extra=after[len(before):]
                assert len(extra)==665 and all(x['stage']=='transition' and int(x['steps'])>0 and x['module']=='9' and x['submodule']=='0' for x in extra)
                water_drop_frames.extend(extra)
                old=[x for x in cm if int(x['identity'])==i]
                new=[x for x in dm if int(x['identity'])==i]
                assert new[:len(old)]==old and all((a['x'],a['y'])==(b['prev_x'],b['prev_y']) for a,b in zip(new,new[1:]))
                states=[x for x in de if int(x['identity'])==i]
                assert states[:2810]==[x for x in ce if int(x['identity'])==i]
                states=states[2810:]
                wet=[x for x in dw if int(x['identity'])==i]
                assert wet[:785]==[x for x in cw if int(x['identity'])==i]
                wet=wet[785:]
                shore=[x for x in ds if int(x['identity'])==i]
                assert shore[:485]==[x for x in cs if int(x['identity'])==i]
                assert all(x['indoors']=='0' and x['screen']=='21' and x['wet']=='1' for x in shore[485:])
                assert [(x['input'],x['x'],x['y']) for x in states]==[(x['input'],x['x'],x['y']) for x in new[2935:]]
                assert [int(x['input']) for x in states]==[32 if f<3120 else 64 if f<3300 else 16 for f in range(2985,3650)]
                assert [(int(x['screen']),int(x['module']),int(x['submodule']),int(x['handler'])) for x in states]==[(21,9,0,6 if f<3007 else 4) for f in range(2985,3650)]
                assert [(int(x['handler']),int(x['auxiliary']),int(x['wet']),int(x['flag2b8'])) for x in wet]==[(6,1,1,2) if f<3007 else (4,0,1,2) for f in range(2985,3650)]
                assert (int(states[22]['x']),int(states[22]['y']))==(2880,1088)
                assert (int(states[-1]['x']),int(states[-1]['y']))==(2808,1159)
                water_drop_swim_moves+=sum(x['handler']=='4' and (m['x'],m['y'])!=(m['prev_x'],m['prev_y']) for x,m in zip(states,new[2935:]))
                water_drop_states.extend(states)
            # This route branches at frame 3300; preserve the entire old water-drop
            # case and require an identical independently matched prefix up to there.
            label='overworld-river-crossing-w1'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            qc=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            require_rows(qc,31500,ROOM_PROPERTY_FIELDS,label)
            qm=[dict(zip(ck,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CROSS_MOVE,')]
            qe=[dict(zip('week identity frame input screen module submodule handler x y'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_EXPLORE,')]
            qw=[dict(zip('week identity frame handler auxiliary wet flag2b8 flippers'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_WATER,')]
            qs=[dict(zip('week identity frame handler wet indoors room room2 entrance screen'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_SHORE,')]
            for rows,start,end in [(qm,0,4250),(qe,175,4300),(qw,2200,4300),(qs,2500,4300)]:
                assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in rows]==[(1,i,f) for i in range(1,8) for f in range(start,end)]
            for i in range(1,8):
                old=[x for x in dc if int(x['identity'])==i]
                new=[x for x in qc if int(x['identity'])==i]
                assert len(old)==3850 and len(new)==4500 and new[:3500]==old[:3500]
                extra=new[3500:]
                assert len(extra)==1000 and all(x['stage']=='transition' and int(x['steps'])>0 and x['module']=='9' for x in extra)
                river_frames.extend(extra)
                before=[x for x in dm if int(x['identity'])==i]
                moves=[x for x in qm if int(x['identity'])==i]
                assert moves[:3250]==before[:3250] and all((a['x'],a['y'])==(b['prev_x'],b['prev_y']) for a,b in zip(moves,moves[1:]))
                states=[x for x in qe if int(x['identity'])==i]
                assert states[:3125]==[x for x in de if int(x['identity'])==i][:3125]
                states=states[3125:]
                wet=[x for x in qw if int(x['identity'])==i]
                assert wet[:1100]==[x for x in dw if int(x['identity'])==i][:1100]
                wet=wet[1100:]
                shore=[x for x in qs if int(x['identity'])==i]
                assert shore[:800]==[x for x in ds if int(x['identity'])==i][:800]
                assert all(x['indoors']=='0' and x['wet']=='1' for x in shore[800:])
                assert all(x['handler']=='4' and x['auxiliary']=='0' and x['wet']=='1' and x['flag2b8']=='2' for x in wet)
                assert [(x['input'],x['x'],x['y']) for x in states]==[(x['input'],x['x'],x['y']) for x in moves[3250:]]
                assert [int(x['input']) for x in states]==[32 if f<3500 else 128 if f<3620 else 32 if f<3750 else 64 if f<3805 else 32 if f<3880 else 64 if f<3906 else 32 for f in range(3300,4300)]
                assert [(int(x['screen']),int(x['module']),int(x['submodule']),int(x['handler'])) for x in states]==[(21 if f<3957 else 29,9,0 if f<3957 or f>=4010 else f-3956 if f<3962 else 6 if f<3990 else 7 if f<3998 else 8,4) for f in range(3300,4300)]
                assert (int(states[657]['x']),int(states[657]['y']))==(2856,1508)
                assert (int(states[710]['x']),int(states[710]['y']))==(2856,1544)
                assert (int(states[-1]['x']),int(states[-1]['y']))==(2856,1624)
                river_crossings+=sum(x['screen']=='29' and x['submodule']=='1' for x in states)
                river_post_scroll_moves+=sum((x['x'],x['y'])!=(x['prev_x'],x['prev_y']) for x in moves[3960:])
                river_states.extend(states)
            # Branch from the first exploration route before its second crossing.
            label='overworld-land-entry-w1'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            ac=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            require_rows(ac,4956,ROOM_PROPERTY_FIELDS,label)
            am=[dict(zip(ck,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CROSS_MOVE,')]
            ae=[dict(zip('week identity frame input screen module submodule handler x y'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_EXPLORE,')]
            al=[dict(zip('week identity frame indoors room room2 entrance module submodule cauldrons helper offer'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('LAND_ENTRY,')]
            for rows,start,end in [(am,0,458),(ae,175,508),(al,506,508)]:
                assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in rows]==[(1,i,f) for i in range(1,8) for f in range(start,end)]
            for i in range(1,8):
                old=[x for x in ec if int(x['identity'])==i]
                new=[x for x in ac if int(x['identity'])==i]
                assert len(new)==708 and new[:575]==old[:575]
                extra=new[575:]
                assert len(extra)==133 and all(x['stage']=='transition' and int(x['steps'])>0 for x in extra)
                land_frames.extend(extra)
                before=[x for x in em if int(x['identity'])==i]
                moves=[x for x in am if int(x['identity'])==i]
                assert moves[:325]==before[:325] and all((a['x'],a['y'])==(b['prev_x'],b['prev_y']) for a,b in zip(moves,moves[1:]))
                states=[x for x in ae if int(x['identity'])==i]
                assert states[:200]==[x for x in es if int(x['identity'])==i][:200]
                states=states[200:]
                assert [(x['input'],x['x'],x['y']) for x in states]==[(x['input'],x['x'],x['y']) for x in moves[325:]]
                assert [int(x['input']) for x in states]==[64 if f<444 else 16 for f in range(375,508)]
                assert [(int(x['screen']),int(x['module']),int(x['submodule']),int(x['handler'])) for x in states]==[(22,9,0,0) if f<487 else (22,15,int(f>487),0) if f<505 else (22,6,0,0) if f==505 else (0,7,15,0) for f in range(375,508)]
                assert (states[-1]['x'],states[-1]['y'])==('1144','3544')
                entries=[x for x in al if int(x['identity'])==i]
                assert [(x['indoors'],x['room'],x['room2'],x['entrance'],x['module'],x['submodule'],x['cauldrons'],x['helper'],x['offer']) for x in entries]==[('1','98','98','32','7','15','1','0','0'),('1','98','98','32','7','15','3','1','0')]
                land_entries.append(entries[-1])
                land_states.extend(states)
            label='overworld-potion-roundtrip-w1'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            pc=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            require_rows(pc,7000,ROOM_PROPERTY_FIELDS,label)
            pm=[dict(zip(ck,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CROSS_MOVE,')]
            pe=[dict(zip('week identity frame input screen module submodule handler x y'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_EXPLORE,')]
            pa=[dict(zip('week identity frame indoors room room2 entrance module submodule cauldrons helper offer'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('LAND_ENTRY,')]
            for rows,start,end in [(pm,0,750),(pe,175,800),(pa,506,800)]:
                assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in rows]==[(1,i,f) for i in range(1,8) for f in range(start,end)]
            for i in range(1,8):
                old=[x for x in ac if int(x['identity'])==i]
                new=[x for x in pc if int(x['identity'])==i]
                assert len(new)==1000 and new[:708]==old
                extra=new[708:]
                assert len(extra)==292 and all(x['stage']=='transition' and int(x['steps'])>0 for x in extra)
                potion_roundtrip.extend(extra)
                oldmoves=[x for x in am if int(x['identity'])==i]
                moves=[x for x in pm if int(x['identity'])==i]
                assert moves[:458]==oldmoves and all((a['x'],a['y'])==(b['prev_x'],b['prev_y']) for a,b in zip(moves,moves[1:]))
                states=[x for x in pe if int(x['identity'])==i]
                assert states[:333]==[x for x in ae if int(x['identity'])==i]
                states=states[333:]
                assert [(x['input'],x['x'],x['y']) for x in states]==[(x['input'],x['x'],x['y']) for x in moves[458:]]
                assert [int(x['input']) for x in states]==[16 if f<600 else 32 for f in range(508,800)]
                actor_rows=[x for x in pa if int(x['identity'])==i]
                assert actor_rows[:2]==[x for x in al if int(x['identity'])==i]
                actor_rows=actor_rows[2:]
                assert all((x['room'],x['room2'],x['entrance'],x['offer'])==('98','98','32','0') for x in actor_rows)
                assert [(int(x['module']),int(x['submodule'])) for x in actor_rows]==[(7,15) if f<524 else (7,0) if f<684 else (15,int(f>684)) if f<702 else (8,f-702) if f<705 else (16,int(f>705)) if f<723 else (9,10) if f<739 else (9,0) for f in range(508,800)]
                assert [(x['module'],x['submodule']) for x in actor_rows]==[(x['module'],x['submodule']) for x in states]
                assert [(x['indoors'],x['cauldrons'],x['helper']) for x in actor_rows]==[('1','3','1') if f<703 else ('0','0','0') for f in range(508,800)]
                assert sum((x['prev_x'],x['prev_y'])!=(x['x'],x['y']) for x in moves[474:634])>=150
                assert (states[-1]['screen'],states[-1]['x'],states[-1]['y'])==('22','3272','1400')
                potion_exits+=1
                potion_states.extend(states);potion_actors.extend(actor_rows)
            label='overworld-eastern-grounds-w1'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            pc=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            ps=[dict(zip('week identity frame input prev_x prev_y x y screen module submodule handler entrance'.split(),x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('EASTERN_PATH,')]
            assert [(int(x['week']),int(x['identity']),int(x['frame'])) for x in ps]==[(1,i,n) for i in range(1,8) for n in range(1187)]
            require_rows(pc,9702,ROOM_PROPERTY_FIELDS,label)
            spans=[(27,128),(104,16),(125,64),(236,16),(333,128),(504,32),(519,160),(606,128),(627,32),(643,160),(656,128),(854,32),(918,128),(1187,16)]
            inputs=[next(value for end,value in spans if n<end) for n in range(1187)]
            for i in range(1,8):
                old=[x for x in chain if int(x['identity'])==i and x['stage'] not in ('edge','transition')]
                new=[x for x in pc if int(x['identity'])==i]
                assert new[:len(old)]==old
                extra=new[len(old):]
                assert len(extra)==1187 and all(x['stage']=='transition' and int(x['steps'])>0 and x['module']=='9' and x['submodule']=='0' for x in extra)
                states=[x for x in ps if int(x['identity'])==i]
                final_move=[x for x in mp if int(x['identity'])==i][-1]
                assert (states[0]['prev_x'],states[0]['prev_y'])==(final_move['x'],final_move['y'])
                assert all((a['x'],a['y'])==(b['prev_x'],b['prev_y']) for a,b in zip(states,states[1:]))
                assert [int(x['input']) for x in states]==inputs
                assert all((x['screen'],x['module'],x['submodule'])==('30','9','0') for x in states)
                assert (states[1031]['x'],states[1031]['y'])==('3744','2035')
                assert (states[-1]['x'],states[-1]['y'])==('3744','1924')
                eastern_frames.extend(extra);eastern_states.extend(states)
        if w<=2:
            label=f'overworld-reentry-w{w}'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            rc=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            rn=16 if w==1 else 2
            rs={**{f'reentry{j}':(9,0) if j<rn-1 else (15,0) for j in range(rn)},**{f'close{j}':(15,1) if j<17 else (6,0) for j in range(18)},'dungeon_entrance':(6,0)}
            rr=[x for x in rc if x['stage'] in rs]
            assert [x for x in rc if x['stage'] not in rs]==[x for x in chain if x['stage'] in ('frame0','frame1','frame2','iris','walkout')]
            require_rows(rr,7*len(rs),ROOM_PROPERTY_FIELDS,label)
            assert [(int(x['identity']),x['stage']) for x in rr]==[(i,stage) for i in range(1,8) for stage in rs]
            assert all(int(x['week'])==w and int(x['steps'])>0 and (int(x['module']),int(x['submodule']))==rs[x['stage']] for x in rr)
            reentry.extend(rr)
            label=f'overworld-roundtrip-w{w}'
            r=capture(label)
            assert read_csv(r.stdout)==prior
            rc2=[dict(zip(keys,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('OW_CHAIN,')]
            reload=[x for x in rc2 if x['stage'].startswith('reload')]
            assert [x for x in rc2 if not x['stage'].startswith('reload')]==[x for x in rc if x['stage']!='dungeon_entrance']
            require_rows(reload,357,ROOM_PROPERTY_FIELDS,label)
            assert [(int(x['week']),int(x['identity']),x['stage'],int(x['module']),int(x['submodule'])) for x in reload]==[(w,i,f'reload{j}',7,15 if j<18 else 0) for i in range(1,8) for j in range(51)]
            assert all(int(x['steps'])>0 for x in reload)
            ik='week identity frame input prev_x prev_y x y'.split()
            ir=[dict(zip(ik,x.split(',')[1:],strict=True)) for x in r.stderr.splitlines() if x.startswith('INSIDE96,')]
            assert [(int(x['week']),int(x['identity']),int(x['frame']),int(x['input'])) for x in ir]==[(w,i,j,16 if j<16 else 32) for i in range(1,8) for j in range(32)]
            for i in range(1,8):
                ii=[x for x in ir if int(x['identity'])==i]
                assert all((a['x'],a['y'])==(b['prev_x'],b['prev_y']) for a,b in zip(ii,ii[1:]))
                assert any(int(x['y'])<int(x['prev_y']) for x in ii[:16]) and any(int(x['y'])>int(x['prev_y']) for x in ii[16:])
            assert sum((x['prev_x'],x['prev_y'])!=(x['x'],x['y']) for x in ir)==217
            roundtrips.extend(reload);inside.extend(ir)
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
    write_rows(out/'original-overworld-entrance-activation.csv',entrance_activation)
    write_rows(out/'original-overworld-reentry-frames.csv',reentry)
    write_rows(out/'original-overworld-dungeon-roundtrip.csv',roundtrips)
    write_rows(out/'original-overworld-dungeon-movement.csv',inside)
    write_rows(out/'original-overworld-actor-comparison.csv',actors)
    write_rows(out/'original-overworld-extended-frames.csv',extended_frames)
    write_rows(out/'original-overworld-extended-positions.csv',extended_positions)
    write_rows(out/'original-overworld-opening-stages.csv',opening_stages)
    write_rows(out/'original-custom-actor-comparison.csv',custom_actors)
    write_rows(out/'original-overworld-week3-frames.csv',week3_frames)
    write_rows(out/'original-overworld-week3-positions.csv',week3_positions)
    write_rows(out/'original-buzzblob-active-comparison.csv',buzzblob)
    write_rows(out/'original-weather-route-chain-comparison.csv',weather_routes)
    write_rows(out/'original-overworld-weather-crossing-frames.csv',weather_crossing)
    write_rows(out/'original-overworld-weather-crossing-positions.csv',crossing_positions)
    write_rows(out/'original-witch-idle-comparison.csv',witch_idle)
    write_rows(out/'original-ledge-hop-comparison.csv',ledge_hops)
    write_rows(out/'original-overworld-ledge-crossing-frames.csv',ledge_crossing)
    write_rows(out/'original-overworld-ledge-crossing-states.csv',ledge_states)
    write_rows(out/'original-oam-prep-comparison.csv',oam_prep)
    write_rows(out/'original-overworld-exploration-frames.csv',exploration)
    write_rows(out/'original-overworld-exploration-states.csv',exploration_states)
    write_rows(out/'original-crab-active-comparison.csv',crabs)
    write_rows(out/'original-palette-rows-comparison.csv',palette_rows)
    write_rows(out/'original-overworld-extended-exploration-frames.csv',extended_exploration)
    write_rows(out/'original-overworld-extended-exploration-states.csv',extended_exploration_states)
    write_rows(out/'original-vertical-hop-comparison.csv',vertical_hops)
    write_rows(out/'original-swimming-comparison.csv',swimming)
    write_rows(out/'original-waterfall-comparison.csv',waterfalls)
    write_rows(out/'original-overworld-waterfall-crossing-frames.csv',waterfall_crossing)
    write_rows(out/'original-overworld-waterfall-crossing-states.csv',waterfall_states)
    write_rows(out/'original-room-actor-prep-comparison.csv',room_actor_prep)
    write_rows(out/'original-overworld-shore-entry-frames.csv',shore_frames)
    write_rows(out/'original-overworld-shore-entry-states.csv',shore_states)
    write_rows(out/'original-fairy-movement-comparison.csv',fairy_movement)
    write_rows(out/'original-fairy-active-comparison.csv',fairy_active)
    write_rows(out/'original-cached-exit-comparison.csv',cached_exits)
    write_rows(out/'original-overworld-cave-roundtrip-frames.csv',cave_frames)
    write_rows(out/'original-overworld-cave-roundtrip-states.csv',cave_states)
    write_rows(out/'original-water-drop-recoil-comparison.csv',water_drop)
    write_rows(out/'original-overworld-water-drop-frames.csv',water_drop_frames)
    write_rows(out/'original-overworld-water-drop-states.csv',water_drop_states)
    write_rows(out/'original-overworld-river-crossing-frames.csv',river_frames)
    write_rows(out/'original-overworld-river-crossing-states.csv',river_states)
    write_rows(out/'original-potion-prep-comparison.csv',potion_preps)
    write_rows(out/'original-overworld-land-entry-frames.csv',land_frames)
    write_rows(out/'original-overworld-land-entry-states.csv',land_states)
    write_rows(out/'original-overworld-land-entry-actors.csv',land_entries)
    write_rows(out/'original-potion-active-comparison.csv',potion_active)
    write_rows(out/'original-overworld-potion-roundtrip-frames.csv',potion_roundtrip)
    write_rows(out/'original-overworld-potion-roundtrip-states.csv',potion_states)
    write_rows(out/'original-overworld-potion-roundtrip-actors.csv',potion_actors)
    write_rows(out/'original-armos-active-comparison.csv',armos)
    write_rows(out/'original-octorok-prep-comparison.csv',octorok_prep)
    write_rows(out/'original-octorok-active-comparison.csv',octorok_active)
    write_rows(out/'original-no-prize-death-comparison.csv',no_prize_death)
    write_rows(out/'original-intraroom-stair-comparison.csv',intraroom_stairs)
    write_rows(out/'original-spiral-stair-comparison.csv',spiral_stairs)
    write_rows(out/'original-locked-door-comparison.csv',locked_doors)
    write_rows(out/'original-interroom-stair-comparison.csv',interroom_stairs)
    write_rows(out/'original-falling-transition-comparison.csv',falling_transitions)
    write_rows(out/'original-room-puzzle-comparison.csv',room_puzzles)
    write_rows(out/'original-sword-door-comparison.csv',sword_doors)
    write_rows(out/'original-boss-return-comparison.csv',boss_returns)
    write_rows(out/'original-floor-hud-comparison.csv',floor_hud)
    write_rows(out/'original-boss-prize-tag-comparison.csv',boss_prize_tag)
    write_rows(out/'original-eastern-grounds-frames.csv',eastern_frames)
    write_rows(out/'original-eastern-grounds-states.csv',eastern_states)
    actual=dict(loading_frames=len(load_frames),iris_frames=sum(x['stage']=='iris' for x in iris_walkout),walkout_frames=sum(x['stage']=='walkout' for x in iris_walkout),movement_frames=len(movement),transition_cases=len(transitions),entrance_lookups=sum(int(x['cases']) for x in entrance_lookups),scroll_transition_cases=len(scroll_transition),screen_transition_frames=sum(x['stage']=='transition' for x in transition_frames),screen_transition_edges=sum(x['stage']=='edge' for x in transition_frames),entrance_activation_cases=len(entrance_activation),reentry_frames=sum(x['stage']!='dungeon_entrance' for x in reentry),dungeon_entrance_prefixes=sum(x['stage']=='dungeon_entrance' for x in reentry),dungeon_roundtrip_frames=len(roundtrips),indoor_movement_frames=len(inside),actor_cases=len(actors),extended_movement_frames=sum(x['stage']=='movement' for x in extended_frames),extended_transition_frames=sum(x['stage']=='transition' for x in extended_frames),week4_outdoor_frames=sum(x['week']=='4' for x in extended_frames),custom_actor_cases=sum(int(x['cases']) for x in custom_actors),week3_outdoor_frames=len(week3_frames),opening_stage_cases=len(opening_stages),buzzblob_active_cases=sum(x['stage']=='buzzblob_active' for x in buzzblob),buzzblob_hit_timer_cases=sum(x['stage']=='buzzblob_hit_timer' for x in buzzblob),buzzblob_combat_cases=sum(x['stage']=='buzzblob_combat' for x in buzzblob),buzzblob_recoil_cases=sum(x['stage']=='buzzblob_recoil' for x in buzzblob),weather_route_calls=sum(int(x['calls']) for x in weather_routes),weather_route_uploads=sum(int(x['uploads']) for x in weather_routes),weather_route_legs=sum(int(x['legs']) for x in weather_routes),weather_crossing_frames=len(weather_crossing),weather_crossing_movement_frames=len(crossing_positions),witch_idle_cases=sum(x['stage']=='witch_idle' for x in witch_idle),witch_boundary_cases=sum(x['stage']=='witch_boundary' for x in witch_idle),ledge_hop_calls=sum(x['calls'] for x in ledge_hops),ledge_hop_landings=sum(x['landings'] for x in ledge_hops),ledge_crossing_frames=len(ledge_crossing),oam_prep_cases=sum(x['cases'] for x in oam_prep),oam_prep_clipped=sum(x['clipped'] for x in oam_prep),oam_prep_killed=sum(x['killed'] for x in oam_prep),exploration_frames=len(exploration),exploration_crossings=sum(x['screen']=='21' and x['submodule']=='1' for x in exploration_states),crab_active_cases=len(crabs),palette_rows_cases=sum(x['cases'] for x in palette_rows),extended_exploration_frames=len(extended_exploration),extended_exploration_crossings=sum(x['submodule']=='1' for x in extended_exploration_states),vertical_hop_calls=sum(x['calls'] for x in vertical_hops),vertical_hop_landings=sum(x['landings'] for x in vertical_hops),vertical_hop_wet_landings=sum(x['wet_landings'] for x in vertical_hops),swimming_calls=sum(x['calls'] for x in swimming),swimming_moved=sum(x['moved'] for x in swimming),waterfall_actor_cases=sum(x['stage']=='waterfall' for x in waterfalls),waterfall_splash_cases=sum(x['stage']=='waterfall_splash' for x in waterfalls),waterfall_dispatch_cases=sum(x['stage']=='waterfall_dispatch' for x in waterfalls),waterfall_trigger_cases=sum(x['stage']=='waterfall_trigger' for x in waterfalls),waterfall_crossing_frames=len(waterfall_crossing),waterfall_swimming_moves=waterfall_moves,room_actor_prep_cases=len(room_actor_prep),shop_item_spawns=sum(int(x['created']) for x in room_actor_prep),shore_frames=len(shore_frames),shore_entries=sum(x['frame']=='2783' and x['indoors']=='1' for x in shore_states),fairy_movement_cases=len(fairy_movement),fairy_active_cases=len(fairy_active),cached_exit_cases=len(cached_exits),cave_roundtrip_frames=len(cave_frames),cave_roundtrip_exits=cave_exits,water_drop_calls=sum(x['calls'] for x in water_drop),water_drop_landings=sum(x['landings'] for x in water_drop),water_drop_frames=len(water_drop_frames),water_drop_swim_moves=water_drop_swim_moves,potion_prep_cases=len(potion_preps),potion_prep_children=sum(int(x['created']) for x in potion_preps),land_entry_frames=len(land_frames),land_entries=len(land_entries),potion_active_cases=sum(x['cases'] for x in potion_active),potion_active_updates=sum(x['active'] for x in potion_active),potion_rollbacks=sum(x['rollbacks'] for x in potion_active),potion_heals=sum(x['heals'] for x in potion_active),potion_roundtrip_frames=len(potion_roundtrip),potion_roundtrip_exits=potion_exits,river_route_frames=len(river_frames),river_crossings=river_crossings,river_post_scroll_moves=river_post_scroll_moves,armos_active_cases=len(armos),eastern_path_frames=len(eastern_frames),eastern_path_moved=sum((x['prev_x'],x['prev_y'])!=(x['x'],x['y']) for x in eastern_states),eastern_path_new_moves=sum((x['prev_x'],x['prev_y'])!=(x['x'],x['y']) and int(x['frame'])>=1032 for x in eastern_states),octorok_prep_calls=sum(int(x['calls']) for x in octorok_prep),octorok_active_cases=len(octorok_active),no_prize_death_cases=len(no_prize_death),intraroom_stair_chains=sum(int(x['chains']) for x in intraroom_stairs),intraroom_stair_calls=sum(int(x['calls']) for x in intraroom_stairs),pit_classifications=sum(int(x['pit_cases']) for x in intraroom_stairs),spiral_stair_chains=len(spiral_stairs),spiral_stair_calls=sum(int(x['calls']) for x in spiral_stairs),locked_door_attempts=sum(x['opened']+x['refused'] for x in locked_doors),locked_door_frames=sum(x['frames'] for x in locked_doors),interroom_stair_chains=len(interroom_stairs),interroom_stair_calls=sum(int(x['calls']) for x in interroom_stairs),fall_chains=sum(int(x['stage_mask'])==0x3ffff for x in falling_transitions),fall_calls=sum(int(x['calls']) for x in falling_transitions if int(x['stage_mask'])==0x3ffff),pit_recovery_chains=sum(int(x['stage_mask'])==3 for x in falling_transitions),pit_recovery_calls=sum(int(x['calls']) for x in falling_transitions if int(x['stage_mask'])==3),room_puzzle_cases=sum(r['cases'] for r in room_puzzles),pressure_plate_attempts=sum(r['plate_attempts'] for r in room_puzzles),pressure_plate_calls=sum(r['plate_calls'] for r in room_puzzles),boss_shutter_cases=sum(r['boss_cases'] for r in room_puzzles),sword_door_cases=sum(r['cases'] for r in sword_doors),sword_door_uploads=sum(r['uploads'] for r in sword_doors),sword_curtain_cuts=sum(r['curtain_cuts'] for r in sword_doors),boss_return_chains=sum(x['chains'] for x in boss_returns),boss_return_ticks=sum(x['ticks'] for x in boss_returns),boss_return_loads=sum(x['loads'] for x in boss_returns),boss_return_in_place=sum(x['in_place'] for x in boss_returns),floor_hud_cases=sum(r['cases'] for r in floor_hud),floor_hud_chains=sum(r['chains'] for r in floor_hud),floor_hud_uploads=sum(r['uploads'] for r in floor_hud),boss_prize_cases=sum(r['cases'] for r in boss_prize_tag),boss_prize_owned=sum(r['owned'] for r in boss_prize_tag),boss_prize_spawned=sum(r['spawned'] for r in boss_prize_tag),boss_prize_full=sum(r['full'] for r in boss_prize_tag),boss_prize_undefeated=sum(r['undefeated'] for r in boss_prize_tag))
    assert actual==COUNTS
    return actual
