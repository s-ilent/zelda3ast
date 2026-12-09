"""Controller-driven Week 1 ordinary shovel use, based on the world gate.
The inherited test initializes both inventories and the screen-edge fixture;
this is not independent reset, a rental purchase, or an unbroken boot route.
"""


def shovel_route_source(source):
    def replace(old, new):
        nonlocal source
        assert source.count(old) == 1, old
        source = source.replace(old, new)
    replace('static uint8 AstCounter(void *unused) { (void)unused; return 0xff; }',
            '''static uint8 AstCounter(void *unused) { (void)unused; return 0xff; }
uint8_t __real_ppu_read(Ppu *, uint8_t);
uint8_t __wrap_ppu_read(Ppu *p, uint8_t adr) { if (adr==0x3c) return 0xff; return __real_ppu_read(p,adr); }''')
    replace('g_ram[0xf340]=ref_ram[0xf340]=f%5;', 'g_ram[0xf340]=ref_ram[0xf340]=0;')
    replace('g_ram[0x202]=ref_ram[0x202]=f;', 'g_ram[0x202]=ref_ram[0x202]=10;')
    # Preserve the existing approach to the screen and use ordinary inputs after it.
    anchor = '      uint16 input=crossing && n>=50 ? '
    assert source.count(anchor) == 1
    start = source.index(anchor)
    end = source.index('\n', start)
    source = source[:end] + '''
      if(n>=175) input=n==175?2:n>=235&&n<259?0x80:n>=259&&n<267?0x20:0;
      if(n>=275) break;''' + source[end:]
    replace('          if(!CheckOpening(sn,minsp,week,id,"transition",fs))return 1;','''          if(!CheckOpening(sn,minsp,week,id,"transition",fs))return 1;
          if(n>=175) {
            unsigned prizes=0, dirt=0;
            for(int k=0;k<16;k++) if(sprite_state[k] && sprite_type[k]>=0xd9 && sprite_type[k]<=0xdb) {
              prizes++;assert(sprite_type[k]==0xda);
            }
            for(int k=0;k<5;k++) dirt+=ancilla_type[k]==0x17;
            fprintf(stderr,"SHOVEL_ROUTE,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\\n",
              id,n,input,current_item_y,link_position_mode,overworld_tileattr[0xd1c>>1],word_7E04B2,
              dirt,prizes,WORD(g_ram[0xf360]),WORD(g_ram[0x2b4]));
          }''')
    return source


def validate_shovel_route(stdout, stderr):
    assert [line for line in stderr.splitlines() if line.startswith('ROOM_EXIT_PASS ')] == [f'ROOM_EXIT_PASS 1 {i}' for i in range(1,8)]
    rows = [list(map(int, line.split(',')[1:])) for line in stderr.splitlines() if line.startswith('SHOVEL_ROUTE,')]
    assert [(r[0],r[1]) for r in rows] == [(i,f) for i in range(1,8) for f in range(175,275)]
    frames = [line.split(',') for line in stderr.splitlines() if line.startswith('OW_CHAIN,')]
    for row in frames:
        assert int(row[4])>0 and all(int(row[i])==0 for i in (6,8,9,10,11)), row
    for i in range(1,8):
        r = {x[1]:x for x in rows if x[0]==i}
        assert r[175][2:7] == [2,21,0,0x34,0] or r[175][2:7] == [2,21,1,0x34,0], r[175]
        assert r[182][5:7] == [0x34,0] and r[183][5:9] == [0xdc6,0xd1c,1,1], r[183]
        assert all(x[5]==0xdc6 for f,x in r.items() if f>=183)
        assert r[234][4]==0 and r[234][7]==0 and r[234][8]==1
        assert r[274][4]==0 and r[274][7:]==[0,0,0x423a,5], r[274]
        assert r[175][9:]==[0x4235,0]
    return f'week=1 avatars=7 matched_chain_calls={len(frames)} shovel_frames={len(rows)} dug_tiles=7 collected_blue_rupees=7 reward_each=5'
