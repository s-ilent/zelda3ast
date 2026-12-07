"""Original-ROM contracts transcribed from AST83's private run_compare.py."""
from dataclasses import dataclass

@dataclass(frozen=True)
class Probe:
    name: str
    track: str
    counts: tuple
    fields: tuple
    wrap: str
    supplemental: bool
    pcs: tuple
    equals: tuple
    semantic: str
    us: int
    restored: bool
    timeout: int

    @property
    def link_flags(self):
        return {'': [], 'r': ['-Wl,--wrap=cart_read'], 'rw': ['-Wl,--wrap=cart_read,--wrap=cart_write']}[self.wrap]

REGISTRY = {}
FULL = 'wram_outside_scratch sram vram cgram oam'
ACTOR = 'wram_non_scratch'
FRAME = (7,14,14,14)

def add(n,t,c,f,wrap='',supp=False,pcs=(),eq=(),semantic='',us=-1,restored=False,timeout=300):
    n = ('original_' if n!='module_identity' else '')+n+'_probe'
    REGISTRY[n] = Probe(n,t,(c,)*4 if isinstance(c,int) else c,tuple(f.split()),wrap,supp,tuple(pcs),tuple(eq),semantic,us,restored,timeout)

for n,c in [('room_header',1728),('room_prefix',1728),('room_special',400)]:
    add(n,'A',c,'non_scratch_wram')
for n,c in [('room_floor',144),('room_objects',576),('room_doors',576),('room_full',576),('room_collision',576)]:
    add(n,'A',c,'non_scratch_wram vram cgram oam' if n=='room_collision' else 'non_scratch_wram','r',True)
for n,pcs in {'world_floor':['818813'],'world_room':['8188c5'],'world_upload':['8282a2'],'world_collision':['8282b6'],'world_tileset':['8282bf'],'world_palette':['8282c7'],'world_lighting':['828346'],'world_actor':['82837b'],'world_gameplay_entry':['828392'],'world_return':['828235','828397']}.items():
    add(n,'A',56,FULL,'rw',True,('82820c',*pcs))
add('world_route','A',144,'nonstack_wram_differences',timeout=90)
add('world_prefix','A',56,FULL,'rw',pcs=('8281e2',),timeout=90)
add('world_hud','A',56,FULL,'rw',pcs=('82820c','828285'),timeout=90)
add('world_entrance','A',56,FULL,'rw',pcs=('82820c','82829f'),timeout=90)
add('spotlight','B',900,'wram_non_scratch dma_config vram cgram oam')
for n,c in [('start_actor',512),('elder_prefix',512),('elder_draw',1536),('elder_active',2048),('elder_dialogue',2048),('extra_actor',512),('opening_npc',2048),('elder_week3',2048)]:
    add(n,'B',c,ACTOR)
for n,c,pc in [('gameplay',35,'82883a'),('landing_prefix',35,'8288c9'),('sprite_frame_prefix',FRAME,'8683b4'),('sprite_frame_return',FRAME,'8683e0'),('dungeon_return',FRAME,'808000')]:
    add(n,'B',c,FULL,'rw',True,(pc,), (('player_oam_scratch','2'),))
add('player_oam','B',FRAME,FULL,'rw',True,eq=(('player_oam_scratch','2'),),semantic='player_oam')
add('consecutive_frame','B',(126,252,252,252),FULL,'rw',True,('808088',),semantic='consecutive')
add('movement','B',(0,280,280,560),FULL,'rw',True,('808088',),semantic='movement')
add('wakeup','B',(952,1204,896,0),FULL,'rw',True,('808088',),semantic='wakeup')
for n,c in [('message_buffer',1460),('message_init',1460),('message_window',176),('message_glyph',4096)]:
    add(n,'B',c,'non_scratch','r')
for n,c,sem in [('dialogue_frame',(973,1225,917,0),'coords'),('dialogue_dismiss',(2478,1778,1470,0),'dismiss'),('post_dialogue',(4144,3388,3080,0),'post')]:
    add(n,'B',c,FULL,'rw',True,('808088',),semantic=sem,timeout=480 if sem=='post' else 300)
add('hud','C',832,'wram_outside_scratch',timeout=90)
add('live_hud','C',1536,'wram_outside_scratch')
add('module_identity','D',72,'raw_wram_differences',us=84,timeout=90)
add('dispatch','D',56,FULL,'rw',eq=(('module','1'),('submodule','0')),timeout=90)
add('tail','D',112,'wram_outside_scratch sram','rw',restored=True,timeout=90)
add('nmi_entrance','D',1212,'wram_nonstack vram_differences cgram_differences oam_differences',us=96,timeout=90)
add('sprite_dma','D',1212,'wram_nonstack vram cgram oam')
for n in ('frame_prepare','frame_dma','frame_nmi','logical_frame'):
    add(n,'D',FRAME,FULL,'rw',True,('808088',) if n=='logical_frame' else ())
add('nmi_channel','D',64,'wram_nonstack vram cgram oam',eq=(('channel_match','1'),),timeout=480)

# Earlier independently checked construction boundaries (AST76/82/83).
add('world_player','A',56,FULL,'rw',True,('82820c','82836d'))
PREFIX_MARKERS = {
    'original_room_exit_probe': 'OW_PREFIX',
    'original_overworld_graphics_probe': 'OW_GFX',
    'original_overworld_palette_probe': 'OW_PAL',
    'original_overworld_actor_probe': 'OW_ACTOR',
}
for n in ('room_exit','overworld_graphics','overworld_palette','overworld_actor'):
    add(n,'A',(4683,3920,3605,1515),FULL,'rw',True,('808088',),semantic='room_exit',timeout=480)

PREFIX_KEYS='week identity steps wram_raw wram_outside_scratch player_oam_scratch sram vram cgram oam screen x y scroll_x scroll_y'.split()

def validate_prefix(p,w,stderr):
    marker=PREFIX_MARKERS[p.name]
    rows=[dict(zip(PREFIX_KEYS,line.split(',')[1:],strict=True))
          for line in stderr.splitlines() if line.startswith(marker+',')]
    assert [r['identity'] for r in rows]==list(map(str,range(1,8))), (p.name,w,'prefix identities')
    for r in rows:
        assert r['week']==str(w) and all(r[k]=='0' for k in FULL.split()), (p.name,w,'prefix divergence',r)
    return rows

def validate(p,w,rows):
    label=f'{p.name}-w{w}'
    for i,r in enumerate(rows,1):
        expected=dict.fromkeys(p.fields,'0');expected.update(p.equals);expected['week']=str(w)
        if p.semantic=='player_oam':expected['ref_pc']='8ab9f4' if w<3 else '8ab9f2'
        if p.semantic=='consecutive':expected['submodule']='0' if r['frame']=='18' else '15'
        if p.semantic=='movement' and int(r['frame'])>=18:expected.update(submodule='0',player_state='0')
        if p.semantic in ('movement','wakeup','coords','dismiss','post','room_exit'):
            expected.update(native_x=r['reference_x'],native_y=r['reference_y'])
        bad={k:(r.get(k),v) for k,v in expected.items() if r.get(k)!=v}
        if p.pcs and r.get('ref_pc') not in p.pcs:bad['ref_pc']=(r.get('ref_pc'),p.pcs)
        assert not bad,(label,'first divergence',i,bad,r)
    count=p.counts[w-1] if w else p.us
    assert len(rows)==count,(label,'row count',len(rows),count)
    if p.semantic=='movement':
        for start in range(0,len(rows),40):
            g=rows[start:start+40];assert [int(r['frame']) for r in g]==list(range(1,41)),(label,'frame sequence',start)
            pos=lambda r:(int(r['native_x'],16),int(r['native_y'],16))
            assert pos(g[25])[0]>pos(g[17])[0] and pos(g[33])[1]>pos(g[25])[1] and pos(g[39])[0]<pos(g[33])[0],(label,'movement path',start)
    if p.semantic=='wakeup' and w!=4:
        n={1:136,2:172,3:128}[w]
        for start in range(0,len(rows),n):
            g=rows[start:start+n];assert [int(r['frame']) for r in g]==list(range(1,n+1)),(label,'frame sequence',start)
            assert g[-1]['module']=='10' and g[-1]['submodule']=='2' and g[-1]['sleep_state']=='4',(label,'wake-up terminal state',g[-1])
    if p.semantic=='dismiss' and w!=4:
        n={1:354,2:254,3:210}[w]
        assert all(rows[i+n-1]['module']=='3' and rows[i+n-1]['message_module']=='0' for i in range(0,count,n)),(label,'dialogue terminal state')
    if p.semantic=='post':
        ends=[r for r in rows if r['free_frames']=='22'];assert len(ends)==(7 if w!=4 else 0),(label,'terminal count')
        assert all(r['module']=='3' and r['player_state']=='0' for r in ends),(label,'terminal state')

    if p.semantic=='room_exit':
        for identity in range(1,8):
            group=[r for r in rows if r['identity']==str(identity)]
            assert group and group[-1]['module']=='4' and group[-1]['submodule']=='0' and sum(r['module']=='11' for r in group)==18, (label,'room exit terminal state',identity)
