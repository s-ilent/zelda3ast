"""Natural rental entrance, purchase, return and adjacent-screen crossing.

Starts at the inherited warm-save and explicit screen-edge fixture, but does
not seed any shop return context, rental ownership or reservation after that.
The shop entrance and exit run through original gameplay and native gameplay.
"""


def rental_roundtrip_source(source):
    def replace(old, new):
        nonlocal source
        assert source.count(old) == 1, old
        source = source.replace(old, new)
    replace('static uint8 AstCounter(void *unused) { (void)unused; return 0xff; }', '''static unsigned native_samples,reference_samples;
static uint8 Sample(unsigned i) { (void)i; return 0xff; }
static uint8 AstCounter(void *unused) { (void)unused; return Sample(native_samples++); }
uint8_t __real_ppu_read(Ppu *, uint8_t);
uint8_t __wrap_ppu_read(Ppu *p, uint8_t adr) { if (adr==0x3c) return Sample(reference_samples++); return __real_ppu_read(p,adr); }''')
    replace('    if (f != 2) continue;', '    if (f != 2) continue;\n    native_samples=reference_samples=0;')
    replace('g_ram[0xf340]=ref_ram[0xf340]=f%5;g_ram[0xf349]=ref_ram[0xf349]=1;', '''g_ram[0xf340]=ref_ram[0xf340]=0;g_ram[0xf349]=ref_ram[0xf349]=0; g_ram[0xf356]=ref_ram[0xf356]=1;
    g_ram[0xf404]=ref_ram[0xf404]=0; WORD(g_ram[0x1e70])=WORD(ref_ram[0x1e70])=0;
    g_ram[0xf2d5]=ref_ram[0xf2d5]=0; WORD(g_ram[0xf2d6])=WORD(ref_ram[0xf2d6])=0;
    g_ram[0xf36d]=ref_ram[0xf36d]=0; WORD(g_ram[0x1e72])=WORD(ref_ram[0x1e72])=0;''')
    replace('link_x_coord=WORD(ref_ram[0x22])=0xcf0;', '''link_x_coord=WORD(ref_ram[0x22])=0xf90;
        BG2HOFS_copy2=BG1HOFS_copy2=WORD(ref_ram[0xe2])=WORD(ref_ram[0xe0])=0xf00;
        camera_x_coord_scroll_low=WORD(ref_ram[0x61c])=0xf7d;
        camera_x_coord_scroll_hi=WORD(ref_ram[0x61e])=0xf7b;
        map16_load_src_off=WORD(ref_ram[0x84])=(map16_load_src_off & 0xff80) | 0x62;''')
    replace('current_area_of_player=WORD(ref_ram[0x700])=0x3c;', 'current_area_of_player=WORD(ref_ram[0x700])=0x3e;')
    replace('assert(submodule_index==1&&overworld_screen_index==0x16);', 'assert(submodule_index==1&&overworld_screen_index==0x17);')
    start = source.index('        for(unsigned n=0;n<(river_crossing?')
    end = source.index('\n', start)
    source = source[:start] + '        for(unsigned n=0;n<1450;n++) {' + source[end:]
    start = source.index('      uint16 input=crossing && n>=50 ? ')
    end = source.index('\n', start)
    source = source[:start] + '''      uint16 input=0;
      if(n>=50) input=n<110?0x10:n<120?0:n<139?0x20:n<259?0x40:n<318?0x10:0;
      if(n>=318) { unsigned t=n-318; input=t>=20 && t<47?0x40:t>=47 && t<98?0x10:t>=99 && t<116?0x40:t==117||t==160||t==300||t==350?0x100:t==260?0x20:t>=360 && t<388?0x80:t>=388 && t<475?0x20:0; }
      if(n>=900) input=n<920?0x20:n<968?0x80:n<1166?0x10:n<1438?0x40:0;''' + source[end:]
    replace('          if(!CheckOpening(sn,minsp,week,id,"transition",fs))return 1;', '''          if(!CheckOpening(sn,minsp,week,id,"transition",fs))return 1;
          assert(native_samples==reference_samples);
          if(n>=50) fprintf(stderr,"PURCHASE,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\\n",id,n,ZeldaGetMainModule(),submodule_index,link_x_coord,link_y_coord,dialogue_message_index,g_ram[0xf349],WORD(g_ram[0x1e70]),g_ram[0x2b9],g_ram[0xf404],WORD(g_ram[0xf360]),WORD(g_ram[0x1e72]),current_item_y,hud_cur_item,native_samples,reference_samples,overworld_screen_index);''')
    replace('if (!exploration || n<175) assert(ZeldaGetMainModule()==9', 'if (n<50) assert(ZeldaGetMainModule()==9')
    replace('if (crossing && (!exploration || n<175)) assert(overworld_screen_index==0x16);', 'if (n<50) assert(overworld_screen_index==0x17);')
    return source


def east_map_source(source):
    assert source.count('if (all && (sc % 8 == 7 || sc >= 56)) continue;') == 1
    assert source.count('if (sc % 8 == 7 || sc >= 56) continue;') == 2
    return source.replace('if (all && (sc % 8 == 7 || sc >= 56)) continue;', 'if (all && sc > 54) continue;').replace('if (sc % 8 == 7 || sc >= 56) continue;', 'if (sc > 54) continue;')


def validate_rental_roundtrip(stderr):
    assert [x for x in stderr.splitlines() if x.startswith('ROOM_EXIT_PASS ')] == [f'ROOM_EXIT_PASS 1 {i}' for i in range(1,8)]
    fields='id frame module submodule x y message shovel reservation index rental funds timer item hud native_samples reference_samples screen'.split()
    rows=[dict(zip(fields,map(int,x.split(',')[1:]),strict=True)) for x in stderr.splitlines() if x.startswith('PURCHASE,')]
    assert [(r['id'],r['frame']) for r in rows] == [(i,f) for i in range(1,8) for f in range(50,1450)]
    chain=[x.split(',') for x in stderr.splitlines() if x.startswith('OW_CHAIN,')]
    assert len(chain)==11550
    assert sum(x[3]=='transition' for x in chain)==10150
    assert all(int(x[4])>0 and all(int(x[i])==0 for i in (6,8,9,10,11)) for x in chain)
    assert all(x['native_samples']==x['reference_samples'] for x in rows)
    for i in range(1,8):
        r={x['frame']:x for x in rows if x['id']==i}
        assert (r[50]['screen'],r[50]['shovel'],r[50]['reservation'],r[50]['funds'])==(23,0,0,16949)
        assert (r[299]['module'],r[318]['module'],r[336]['module'])==(15,7,7)
        assert (r[436]['module'],r[436]['submodule'],r[436]['message'])==(14,2,42)
        assert r[620]['shovel']==r[620]['reservation']==0
        assert (r[621]['message'],r[621]['shovel'],r[621]['reservation'],r[621]['index'],r[621]['funds'],r[621]['timer'],r[621]['item'])==(44,1,3,2,16849,36000,21)
        assert r[670]['module']==7 and r[778]['module']==15
        assert (r[833]['module'],r[833]['submodule'],r[833]['screen'])==(9,0,23)
        assert (r[1323]['screen'],r[1323]['submodule'])==(22,1)
        assert (r[1449]['module'],r[1449]['submodule'],r[1449]['screen'],r[1449]['x'],r[1449]['y'])==(9,0,22,3481,1214)
        assert all((x['shovel'],x['reservation'],x['index'],x['funds'],x['rental']&1)==(1,3,2,16849,1) for f,x in r.items() if f>=621)
        assert r[1449]['timer']==35172
    return f'week=1 avatars=7 purchases=7 outdoor_returns=7 treasure_screen_crossings=7 transition_frames=10150 chained_comparisons={len(chain)} reference_instructions={sum(int(x[4]) for x in chain)}'
