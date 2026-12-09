"""Original Week 1 reserved shovel treasure, controller-driven after the inherited edge fixture.

The initial rental inventory/reservation is explicit; this is not a rental NPC
purchase, independent reset, or a continuous route from boot. No reference state
is copied after fixture initialization. Reuse the inherited logical-frame masks.
"""


def buried_treasure_route_source(source):
    def replace(old, new):
        nonlocal source
        assert source.count(old) == 1, old
        source = source.replace(old, new)
    replace('static uint8 AstCounter(void *unused) { (void)unused; return 0xff; }',
            '''static uint8 AstCounter(void *unused) { (void)unused; return 0xff; }
uint8_t __real_ppu_read(Ppu *, uint8_t);
uint8_t __wrap_ppu_read(Ppu *p, uint8_t adr) { if (adr==0x3c) return 0xff; return __real_ppu_read(p,adr); }''')
    replace('g_ram[0xf340]=ref_ram[0xf340]=f%5;', 'g_ram[0xf340]=ref_ram[0xf340]=0;')
    replace('g_ram[0x202]=ref_ram[0x202]=f;', '''g_ram[0x202]=ref_ram[0x202]=10;
    // Original reservation 2 is on the screen reached by this fixture.
    // Initialize ownership and unclaimed reservation identically as test input.
    WORD(g_ram[0x1e70])=WORD(ref_ram[0x1e70])=2;
    g_ram[0x2b9]=ref_ram[0x2b9]=1;
    g_ram[0xf404]=ref_ram[0xf404]=1;
    g_ram[0xf2d5]=ref_ram[0xf2d5]=0;
    WORD(g_ram[0xf2d6])=WORD(ref_ram[0xf2d6])=0;
    g_ram[0xf36d]=ref_ram[0xf36d]=0;
    WORD(g_ram[0x1e72])=WORD(ref_ram[0x1e72])=36000;''')
    anchor = '      uint16 input=crossing && n>=50 ? '
    assert source.count(anchor) == 1
    start = source.index(anchor)
    end = source.index('\n', start)
    # These are fixed controller inputs, with no fixture mutation after the
    # inherited edge setup. Walk around the rocks and trees, face the actual
    # reserved tile, dig, let the pickup settle, walk to it, dismiss the message,
    # then move again. Both machines consume the same inputs independently.
    source = source[:end] + '''
      if(n>=175) input=n<186?0x80:n<207?0x10:n<255?0x40:n<335?0x10:n<362?0x40:n<381?0x10:n==381?0x40:n==383?2:n>=450&&n<505?0x40:n==610?0x100:n>=620&&n<640?0x80:0;
      if(n>=650) break;''' + source[end:]
    replace('          if(!CheckOpening(sn,minsp,week,id,"transition",fs))return 1;', '''          if(!CheckOpening(sn,minsp,week,id,"transition",fs))return 1;
          if(n>=175) {
            unsigned pieces=0, sx=0, sy=0, sz=0, delay=0;
            for(int k=0;k<16;k++) if(sprite_state[k] && sprite_type[k]==0xeb) {
              pieces++; sx=Sprite_GetX(k); sy=Sprite_GetY(k); sz=sprite_z[k]; delay=sprite_delay_aux4[k];
            }
            fprintf(stderr,"TREASURE_ROUTE,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\\n",
              id,n,input,ZeldaGetMainModule(),submodule_index,link_x_coord,link_y_coord,link_direction_facing,
              current_item_y,link_position_mode,overworld_tileattr[0x78e>>1],word_7E04B2,pieces,sx,sy,sz,delay,
              WORD(g_ram[0x1e70]),g_ram[0x2b9],g_ram[0xf404],g_ram[0xf2d5],g_ram[0xf2d6],g_ram[0xf36d],
              WORD(g_ram[0x2b4]),WORD(g_ram[0x1e72]),messaging_module,text_render_state,dialogue_message_index);
          }''')
    return source


def validate_buried_treasure_route(stdout, stderr):
    assert [line for line in stderr.splitlines() if line.startswith('ROOM_EXIT_PASS ')] == [f'ROOM_EXIT_PASS 1 {i}' for i in range(1, 8)]
    fields = 'id frame input module submodule x y facing item pose tile dug pieces sx sy z delay selection index rental shop screen heart score timer messaging text message'.split()
    rows = [dict(zip(fields, map(int, line.split(',')[1:]), strict=True)) for line in stderr.splitlines() if line.startswith('TREASURE_ROUTE,')]
    assert [(r['id'], r['frame']) for r in rows] == [(i, f) for i in range(1, 8) for f in range(175, 650)]
    frames = [line.split(',') for line in stderr.splitlines() if line.startswith('OW_CHAIN,')]
    for row in frames:
        assert int(row[4]) > 0 and all(int(row[i]) == 0 for i in (6, 8, 9, 10, 11)), row
    for i in range(1, 8):
        r = {x['frame']: x for x in rows if x['id'] == i}
        assert r[175]['selection'] == 2 and r[175]['index'] == 1 and r[175]['rental'] & 1 and r[175]['heart'] == 0
        assert r[175]['score'] == 0 and r[175]['shop'] == r[175]['screen'] == 0
        assert r[383]['input'] == 2 and r[383]['item'] == 21 and r[383]['facing'] == 4
        assert (r[390]['tile'], r[390]['dug'], r[390]['pieces']) == (0x34, 0, 0)
        assert (r[391]['tile'], r[391]['dug'], r[391]['pieces'], r[391]['delay']) == (0xdc6, 0x78e, 1, 47)
        assert all(x['tile'] == 0xdc6 for f, x in r.items() if f >= 391)
        assert r[450]['pose'] == 0 and r[450]['delay'] == 0
        assert all(r[f]['pieces'] == 1 for f in range(391, 490))
        assert r[489]['z'] == 0 and r[489]['selection'] == 2
        assert (r[490]['pieces'], r[490]['heart'], r[490]['score'], r[490]['selection'], r[490]['index']) == (0, 1, 100, 0, 0)
        assert r[490]['rental'] & 1 == 0 and (r[490]['shop'], r[490]['screen']) == (0x10, 1)
        assert (r[490]['module'], r[490]['submodule']) == (14, 2)
        assert r[610]['input'] == 0x100 and r[612]['module'] == 9
        assert all((x['heart'], x['score'], x['selection'], x['pieces']) == (1, 100, 0, 0) for f, x in r.items() if f >= 490)
        assert r[649]['x'] > r[619]['x'] and r[649]['module'] == 9 and r[649]['submodule'] == 0
        assert r[649]['timer'] < r[175]['timer']
    return f'week=1 avatars=7 matched_chain_calls={len(frames)} treasure_frames={len(rows)} reserved_digs=7 collected_heart_pieces=7 reward_each=100 messages_completed=7'
