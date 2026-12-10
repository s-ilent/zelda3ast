/* Included by sprite.c. AST34/41 corpus layout; configuration owns copied data. */
static struct {
  bool enabled;
  unsigned week;
  bool weather_hook;
  uint8 (*counter_sample)(void *);
  void *counter_context;
  uint8 props[8][243], bank9[32768], damage[0x800], buzzblob_chars[18];
  uint8 buzzblob_walk[3][8], recoil_masks[32];
  int8 bee_spawn_vel[8], bee_release_vel[8];
  uint8 event_prize_items[4];
  uint8 bee_spawn_delay[4], bee_body[2], bee_target_offset[4], bee_attack_limit[2];
  uint8 crab_walk[2][4], crab_chars[4], crab_flags[4];
  uint8 octorok_health[2], octorok_damage[2];
  DrawMultipleData armos_tiles[2], eyegore_tiles[48], moldorm_head[16], moldorm_seg[8], boss_explosion[32];
  uint8 moldorm_eyes[16], moldorm_body[2];
  uint8 octorok_dir[4], octorok_xvel[4], octorok_yvel[4], octorok_flags[4];
  uint8 octorok_delay[2], octorok_next[4], octorok_mouth[2][20];
  uint8 octorok_spit_xvel[4], octorok_spit_yvel[4], octorok_body[2][8];
  int16 octorok_spit_x[4], octorok_spit_y[4], octorok_draw_x[9], octorok_draw_y[9];
  uint8 octorok_draw_char[9], octorok_draw_flags[9];
  uint8 octorok_stone_body, octorok_stone_crumble_char, octorok_stone_flags[16];
  int16 octorok_stone_x[16], octorok_stone_y[16];
  int16 crab_x[4], shop_item_x[9];
  uint8 shop_rooms[13], rental_sword[3], rental_shovel[4];
  uint8 rental_draw_parent[32], rental_draw_offer[56];
  uint8 attendant_draw[16 * 16], attendant_idle_graphics[2];
  uint8 helper_rooms[8], helper_screens[6];
  uint16 helper_dx[8], helper_dy[8];
  uint8 helper_draw[32], helper_head_tile[8], helper_head_flip[8];
  uint16 helper_active_message[2], helper_offer_message[4], helper_price[4], helper_max_message[2];
  uint8 helper_capacity_limit[4], helper_capacity[7], helper_offer_index[7], helper_arrow_refill[7], helper_bomb_refill[7];
  uint16 attendant_hidden_x[2], attendant_hidden_y[2], attendant_message[4];
  uint16 rental_message[8], rental_shovel_feedback[4];
  uint8 potion_mask[4];
  int16 potion_dy[4], potion_dx[4];
  uint16 potion_helper_y, potion_helper_x;
  uint8 potion_draw[3][2][32], potion_assistant_draw[2][16];
  uint16 shop_prep[13];
  uint8 secret[5][23], secret_subst[64], secret_mask[16], secret_item[16], terrain_flags[9], terrain_sfx[9];
  uint8 event_actor_home[4], event_actor_mask[4], event_actor_location[32], event_actor_indoors[32];
  uint8 event_actor_prep_gfx, event_actor_active_gfx, event_actor_active_delay;
  uint16 dungeon[144], overworld[3][80];
  uint16 ending_elder_x[3], ending_elder_y[3];
  uint16 ending_zelda_x[3], ending_zelda_y[3];
  uint8 ending_zelda_direction[4];
  uint8 witch_stir[128], witch_body[24], witch_face[16];
  uint8 weather_npc_alternate[26 * 32];
  uint8 weather_route_anim[2][9][8], weather_route_anim_len[2][9];
  uint8 weather_route_delay[2][9], weather_route_dir[2][9];
  uint8 weather_route_target[2][8], weather_route_walk[2][8][2], weather_route_vel[4];
  uint16 weather_door_pos, weather_door_mask, weather_door_match, weather_door_tiles[2];
  uint16 weather_npc_hidden_x[2], weather_npc_hidden_y[2];
  uint16 witch_message[3], heart_piece_message[4];
  uint8 witch_episode_mask[4], witch_facing[4];
  uint8 barrier_x[124], barrier_y[124], barrier_size[124];
  uint16 ending_effect_x[8], ending_effect_y[8];
  uint8 ending_sparkle_offset[8], ending_sword_draw[12], ending_sword_sparkle[8], ending_sword_pflags;
  uint16 ending_sword_effect_oam[4];
  uint8 ending_burst_count[0x34];
  uint16 ending_burst_draw[0x34][8][3];
} ast_sprites;
static unsigned AstRead16(const uint8 *p) { return p[0] | p[1] << 8; }
static unsigned AstRead24(const uint8 *p) { return AstRead16(p) | p[2] << 16; }
static size_t AstRomOffset(unsigned a) { return ((a >> 16) & 127) * 32768u + (a & 32767); }
static bool AstCheckList(const uint8 *bank, unsigned start, unsigned lo, unsigned hi, bool dungeon) {
  if (start < lo || start >= hi) return false;
  unsigned p = start + dungeon, slots = 0;
  for (; p < hi && p - start <= 256; p += 3) {
    if (bank[p] == 255) return true;
    if (p + 3 >= hi) return false;
    unsigned y = bank[p], x = bank[p+1], id = bank[p+2];
    if (dungeon) {
      if (id == 0xe4 && (y == 0xfd || y == 0xfe)) { if (!slots) return false; continue; }
      if (id != 0xe4 && x >= 0xe0) { if (!id) return false; continue; }
      if (id >= 243 || ++slots > 16) return false;
    }
  }
  return false;
}
/* Bounded bank02 stream decoder for the AST damage asset. */
static bool AstDecodeDamage(const uint8 *src, size_t size, uint8 *dst) {
  unsigned in = 0, out = 0;
  while (in < size) {
    unsigned c = src[in++], count;
    if (c == 255) return out == 0x6c0;
    if ((c & 0xe0) == 0xe0) {
      if (in >= size) return false;
      count = ((c & 3) << 8) + src[in++] + 1;
      c = (c << 3) & 0xe0;
    } else { count = (c & 31) + 1; c &= 0xe0; }
    if (count > 0x800 - out) return false;
    unsigned need = c == 0 ? count : (c & 0x80) || c == 0x40 ? 2 : 1;
    if (need > size - in) return false;
    if (c == 0) { memcpy(dst + out, src + in, count); in += count; out += count; }
    else if (c & 0x80) {
      unsigned offset = src[in] * 256 + src[in+1]; in += 2;
      if (offset >= out) return false;
      while (count--) dst[out++] = dst[offset++];
    } else if (c == 0x40) {
      for (unsigned i = 0; i < count; i++) dst[out++] = src[in + (i & 1)];
      in += 2;
    } else {
      unsigned v = src[in++];
      while (count--) { dst[out++] = v; if (c == 0x60) v++; }
    }
  }
  return false;
}
void Sprite_LoadAstDamageData(void) {
  if (!ast_sprites.enabled) abort();
  memcpy(g_ram + 0x14000, ast_sprites.damage, 0x6c0);
  for (unsigned i = 0; i < sizeof ast_sprites.damage; i++) {
    enemy_damage_data[2*i] = g_ram[0x14000+i] >> 4;
    enemy_damage_data[2*i+1] = g_ram[0x14000+i] & 15;
  }
}
void Sprite_ClearAstConfig(void) {
  ast_sprites.enabled = false;
  ast_sprites.counter_sample = NULL;
  ast_sprites.counter_context = NULL;
}
// Type $11 is the original broadcast event actor, not ALTTP's Hinox.
// The relocated wrapper supplies the table addresses; no event records are
// embedded in the executable. Type $36 likewise has an original prep body.
static bool AstConfigureCustomActors(const uint8 *rom) {
  const uint8 *p = rom + AstRomOffset(0x8688a1);
  const uint8 *a = rom + AstRomOffset(0x869e47);
  const uint8 *q = rom + AstRomOffset(0x868af3);
  unsigned prep = AstRead24(p+1), active = AstRead24(a+1), other = AstRead24(q+1);
  if (p[0]!=0x22 || a[0]!=0x22 || q[0]!=0x22 || p[4]!=0x60 || a[4]!=0x60 || q[4]!=0x60 ||
      (prep>>16)!=0x9f || (active>>16)!=0x9f || (other>>16)!=0x9f ||
      (prep&65535)<0x8050 || (prep&65535)>0xff00 || (active&65535)<0x8000 || (active&65535)>0xff00 ||
      (other&65535)<0x8000 || (other&65535)>0xffc0) return false;
  p=rom+AstRomOffset(prep); a=rom+AstRomOffset(active); q=rom+AstRomOffset(other);
  if (memcmp(p,"\x8b\x4b\xab\xfe\xa0\x0b\xad\xb2\x02\x4a\xa8\xb9",12) ||
      p[0x13]!=0xd9 || p[0x4f]!=0xb9 || p[0x6a]!=0xd9 || p[0x87]!=0xad ||
      AstRead16(p+0xc)!=(prep&65535)-12 || AstRead16(p+0x14)!=(prep&65535)-16 ||
      AstRead16(p+0x50)!=(prep&65535)-48 || AstRead16(p+0x6b)!=(prep&65535)-80 ||
      memcmp(a+8,"\xbd\x10\x0d\x8d\x6c\x1e",6) ||
      memcmp(a+0x28,"\xae\xa0\x0f\xaf\xdb\xf2\x7e\x3d\xb0\x0d",10) ||
      a[0x63]!=0xad || a[0x69]!=0xad ||
      AstRead16(a+0x64)!=(active&65535)+0xa4 || AstRead16(a+0x6a)!=(active&65535)+0xb2 ||
      AstRead16(p+0x88)<0x8000) return false;
  if (memcmp(q,"\x8b\x4b\xab\x20",4) || AstRead16(q+4)!=(other&65535)+8 ||
      memcmp(q+6,"\xab\x6b\xfe\xa0\x0b\x9e\x80\x0d\xad\xdb\x04\xc9\x02\xd0\x05\xa9\x04\x9d\x80\x0d\xa5\x1b",21)) return false;
  memcpy(ast_sprites.event_actor_home,p-16,4);
  memcpy(ast_sprites.event_actor_mask,p-12,4);
  memcpy(ast_sprites.event_actor_location,p-80,32);
  memcpy(ast_sprites.event_actor_indoors,p-48,32);
  for(unsigned i=0;i<32;i++) if(ast_sprites.event_actor_indoors[i]>1) return false;
  ast_sprites.event_actor_prep_gfx=rom[AstRomOffset(0x9f0000|AstRead16(p+0x88))];
  ast_sprites.event_actor_active_gfx=a[0xa4];
  ast_sprites.event_actor_active_delay=a[0xb2];
  // Resolve the original weather NPC's renderer and both route handlers.
  const uint8 *w=rom+AstRomOffset(0x86b576);
  unsigned npc=AstRead24(w+1);
  if (w[0]!=0x22 || w[4]!=0x60 || (npc>>16)!=0x9f ||
      (npc&65535)<0x8000 || (npc&65535)>0xf500) return false;
  w=rom+AstRomOffset(npc);
  unsigned draw=0x9f0000|AstRead16(w+0x25);
  if (w[0x24]!=0x20 || draw!=npc+0x242) return false;
  const uint8 *d=rom+AstRomOffset(draw);
  if (memcmp(d+3,"\x22\x9a\xea\x86\xbd\xc0\x0d",7) ||
      d[0x43]!=0xbd || AstRead16(d+0x44)!=(draw&65535)-0xa8 ||
      d[0x82]!=0xbd || AstRead16(d+0x83)!=(draw&65535)-0x28 ||
      d[0xbe]!=0xbd || AstRead16(d+0xbf)!=(draw&65535)-0x10) return false;
  memcpy(ast_sprites.witch_stir,d-0xa8,128);
  memcpy(ast_sprites.witch_body,d-0x28,24);
  memcpy(ast_sprites.witch_face,d-0x10,16);
  // $9F alternate draw: four packed 8-byte OAM records per frame.
  unsigned alt_addr = AstRead16(w+0x20);
  if (w[0x1f]!=0x20 || alt_addr<0x8340 || alt_addr>0xffdb) return false;
  const uint8 *alt=rom+AstRomOffset(0x9f0000|alt_addr);
  if (memcmp(alt,"\x8b\x4b\xab\xa9\x04\x85\x06\x64\x07\xc2\x20\xbd\xc0\x0d\x29\xff\x00\x0a\x0a\x0a\x0a\x0a\x69",23) ||
      memcmp(alt+0x19,"\x85\x08\xe2\x20\x22\x38\xd6\x85\x22\x93\xcd\x86\xab\x60",14)) return false;
  unsigned table=AstRead16(alt+0x17);
  if (table<0x8000 || table+sizeof(ast_sprites.weather_npc_alternate)!=alt_addr) return false;
  const uint8 *records=rom+AstRomOffset(0x9f0000|table);
  for (unsigned i=0;i<sizeof(ast_sprites.weather_npc_alternate);i+=8) {
    if (AstRead16(records+i)!=(uint16)(int16)(int8)records[i] ||
        AstRead16(records+i+2)!=(uint16)(int16)(int8)records[i+2] ||
        records[i+6]!=0 || (records[i+7]!=0 && records[i+7]!=2)) return false;
  }
  memcpy(ast_sprites.weather_npc_alternate,records,sizeof(ast_sprites.weather_npc_alternate));
  unsigned indoor = AstRead16(w+0xd);
  if (w[0xc]!=0x4c || indoor<0x8000 || indoor>0xffc0) return false;
  const uint8 *iw=rom+AstRomOffset(0x9f0000|indoor);
  for (unsigned side=0;side<2;side++) {
    const uint8 *wrapper=side?iw:w;
    unsigned off=side?0x33:0x46, entry=AstRead16(wrapper+off);
    if (entry<0x8000 || entry>0xfffc) return false;
    const uint8 *jump=rom+AstRomOffset(0x9f0000|entry);
    if (jump[0]!=0x20 || jump[3]!=0x60) return false;
    unsigned addr=AstRead16(jump+1);
    if (addr<0x8000 || addr>0xff00) return false;
    const uint8 *h=rom+AstRomOffset(0x9f0000|addr);
    if (!side) {
      const uint8 *door=h+0x9c;
      if (memcmp(door,"\xfe\x90\x0d\xfe\x90\x0d\xda\xc2\x30\xa2",10) ||
          memcmp(door+12,"\x9b\xbf\x00\x20\x7e\x0a\x0a\x0a\xaa\xbf\x02\x80\x8f\x29",14) ||
          door[28]!=0xc9 || memcmp(door+31,"\xf0\x04\xe2\x30\xfa\x60\xbb\x18\x22",9) ||
          AstRead24(door+40)!=0x9bc10e) return false;
      unsigned pos=AstRead16(door+10);
      if ((pos&1) || pos>=0x1ffe) return false;
      ast_sprites.weather_door_pos=pos;
      ast_sprites.weather_door_mask=AstRead16(door+26);
      ast_sprites.weather_door_match=AstRead16(door+29);
      const uint8 *d=rom+AstRomOffset(AstRead24(door+40));
      if (memcmp(d,"\xb0\x0c\xa9",3) || memcmp(d+5,"\x22\x38\xc1\x9b\xa9",5) ||
          memcmp(d+12,"\x80\x0a\xa9",3) || memcmp(d+17,"\x22\x38\xc1\x9b\xa9",5) ||
          memcmp(d+24,"\x9f\x02\x20\x7e\xa0\x02\x00\x22\x3f\xc1\x9b\xe2\x30\xa9\x01\x85\x14\x6b",18)) return false;
      ast_sprites.weather_door_tiles[0]=AstRead16(d+3);
      ast_sprites.weather_door_tiles[1]=AstRead16(d+10);
      if (ast_sprites.weather_door_tiles[0]>=4096 || ast_sprites.weather_door_tiles[1]>=4096) return false;
    }
    unsigned n=side?5:9, m=side?6:8;
    unsigned ops[]={0x10,0x15,side?0x54:0x52,side?0x5e:0x5c,
                    side?0x69:0x67,side?0x7e:0x7c,side?0x83:0x81,side?0x97:0xe0};
    unsigned t[8];
    for (unsigned j=0;j<8;j++) {
      if (h[ops[j]]!=0xb9) return false;
      t[j]=AstRead16(h+ops[j]+1);
      if (t[j]<0x8000 || t[j]>0xfff7) return false;
    }
    const uint8 *bank=rom+AstRomOffset(0x9f8000);
    #define ROUTE_BYTE(a) bank[(a)-0x8000]
    for (unsigned j=0;j<n;j++) {
      unsigned ptr=ROUTE_BYTE(t[0]+j)|ROUTE_BYTE(t[1]+j)<<8;
      ast_sprites.weather_route_anim_len[side][j]=0;
      ast_sprites.weather_route_delay[side][j]=ROUTE_BYTE(t[2]+j);
      ast_sprites.weather_route_dir[side][j]=ROUTE_BYTE(t[3]+j);
      if (ptr==0xffff) continue;
      if (ptr<0x8000 || ptr>0xfff8) return false;
      for (unsigned f=0;f<8;f++) {
        uint8 v=ROUTE_BYTE(ptr+f);
        if (v!=0xff && v>=26) return false;
        ast_sprites.weather_route_anim[side][j][f]=v;
        if (f && v==0xff) {ast_sprites.weather_route_anim_len[side][j]=f+1;break;}
      }
      if (!ast_sprites.weather_route_anim_len[side][j] || ast_sprites.weather_route_dir[side][j]>=4) return false;
    }
    for (unsigned j=0;j<m;j++) {
      ast_sprites.weather_route_target[side][j]=ROUTE_BYTE(t[7]+j);
      unsigned ptr=ROUTE_BYTE(t[5]+j)|ROUTE_BYTE(t[6]+j)<<8;
      if (ptr==0xffff) { ast_sprites.weather_route_walk[side][j][0]=ast_sprites.weather_route_walk[side][j][1]=0xff;continue; }
      if (ptr<0x8000 || ptr>0xfffe || ROUTE_BYTE(ptr)>=26 || ROUTE_BYTE(ptr+1)>=26) return false;
      ast_sprites.weather_route_walk[side][j][0]=ROUTE_BYTE(ptr);
      ast_sprites.weather_route_walk[side][j][1]=ROUTE_BYTE(ptr+1);
    }
    if (side && memcmp(ast_sprites.weather_route_vel,bank+t[4]-0x8000,4)) return false;
    memcpy(ast_sprites.weather_route_vel,bank+t[4]-0x8000,4);
    #undef ROUTE_BYTE
  }
  for (unsigned i=0;i<2;i++) {
    const uint8 *p=w+(i?0x946:0x87);
    if (p[20]!=0x60) return false;
    static const uint8 dest[]={0x00,0x20,0x10,0x30};
    for(unsigned j=0;j<4;j++)
      if(p[j*5]!=0xa9 || p[j*5+2]!=0x9d || p[j*5+3]!=dest[j] || p[j*5+4]!=0x0d) return false;
    ast_sprites.weather_npc_hidden_y[i]=p[1]|p[6]<<8;
    ast_sprites.weather_npc_hidden_x[i]=p[11]|p[16]<<8;
  }
  return true;
}
bool Sprite_ConfigureAst(const uint8 *rom, size_t len, unsigned week, bool restored) {
  Sprite_ClearAstConfig();
  if (!rom || week < 1 || week > 4 || len != (restored ? 0x400000u : 0x100000u)) return false;
  const uint8 *b = rom + 9 * 32768u;
  if (memcmp(b+0x447a, "\xc2\x30\xda\xad\x8e\x04\x0a\xaa\xbf", 9) || AstRead24(b+0x4483) != 0x89dc18) return false;
  unsigned d = AstRead24(b+0x46dc), a = AstRead24(b+0x46ec), w = AstRead24(b+0x46fa);
  if (d>>16 != 0x89 || a>>16 != 0x89 || w>>16 != 0x89 || d != w+160 || (a != d && a != d+160)) return false;
  d &= 32767; a &= 32767; w &= 32767;
  if (w < 0x5d38 || a+160 > 0x65f0 || b[0x46db]!=0xbf || b[0x46eb]!=0xbf || b[0x46f9]!=0xbf) return false;
  bool hook = restored && week <= 2;
  if (hook ? memcmp(b+0x46f1,"\x20\xf0\xe5",3) : memcmp(b+0x46f1,"\xad\xdb\x04",3)) return false;
  for (unsigned i=0;i<144;i++) {
    unsigned p=AstRead16(b+0x5c18+2*i);
    if (p<0x8000 || !AstCheckList(b,p&32767,0x5d38,w,true)) return false;
    ast_sprites.dungeon[i]=p&32767;
  }
  unsigned tables[]={d,a,w};
  for (unsigned j=0;j<3;j++) for(unsigned i=0;i<80;i++) {
    unsigned p=AstRead16(b+tables[j]+2*i);
    if (p<0x8000 || !AstCheckList(b,p&32767,a+160,0x65f0,false)) return false;
    ast_sprites.overworld[j][i]=p&32767;
  }
  /* Order matches the eight actual absolute indexed loads in the property routine. */
  static const unsigned base[]={0x0dafde,0x0db0d1,0x0db3aa,0x0db590,0x0db683,0x0db1c4,0x0db49d,0x0db2b7};
  size_t load=AstRomOffset(0x0db781);
  if (memcmp(rom+load-11,"\x22\xcf\xb7\x8d\x5a\x8b\x4b\xab\xbc\x20\x0e",11)) return false;
  for(unsigned i=0;i<8;i++) {
    size_t op=load+6*i;
    if(i==7) op=AstRomOffset(0x0db7c1); /* separate palette entry */
    if(rom[op]!=0xb9 || AstRead16(rom+op+1)!=(base[i]&65535))return false;
    memcpy(ast_sprites.props[i],rom+AstRomOffset(base[i]),243);
  }
  size_t loader = AstRomOffset(0x82f2c8);
  const uint8 *l = rom + loader;
  if (memcmp(l, "\xa9\x00\x85\x00\xa9\x40\x85\x01\xa9\x7f\x85\x02\xa9", 13) ||
      memcmp(l+14, "\x85\xc8\xa9", 3) || memcmp(l+18, "\x85\xc9\xa9\x83\x85\xca", 6)) return false;
  unsigned ptr = l[13] | l[17] << 8;
  if (ptr < 0x8000) return false;
  size_t damage = AstRomOffset(0x830000 | ptr);
  if (!AstDecodeDamage(rom + damage, 0x10000 - ptr, ast_sprites.damage)) return false;
  if (!restored) {
    // Original scheduled enemy-prize override, $86:EBB3..EBCA.
    const uint8 *event_prize = rom + AstRomOffset(0x86ebb3);
    if (memcmp(event_prize, "\xad\x16\x1e\xf0\x13\xbd\xe0\x0b\x29\x0f\xf0\x2c\x22\xd7\xb9\x8d\x29\x03\xa8\xb9", 20)) return false;
    unsigned event_items = AstRead16(event_prize + 20);
    if (event_items < 0x8000 || event_items > 0xfffc) return false;
    memcpy(ast_sprites.event_prize_items, rom + AstRomOffset(0x860000 | event_items), 4);
    for (unsigned i=0;i<4;i++)
      if (ast_sprites.event_prize_items[i] < 0xd8 || ast_sprites.event_prize_items[i] >= 0xe4) return false;
    // Original D3 is the broadcast dungeon helper, not ALTTP Stal.
    const uint8 *helper_wrap = rom + AstRomOffset(0x869125);
    if (helper_wrap[0] != 0x22 || helper_wrap[3] != 0x9f || helper_wrap[4] != 0x60) return false;
    unsigned helper_pc = AstRead16(helper_wrap + 1);
    if (helper_pc < 0x802e || helper_pc > 0xff50) return false;
    const uint8 *helper = rom + AstRomOffset(0x9f0000 | helper_pc);
    if (memcmp(helper, "\x8b\x4b\xab\x20", 4) || AstRead16(helper+4) != helper_pc+8 ||
        memcmp(helper+6, "\xab\x6b\xfe\xa0\x0b\x9e\xc0\x0d", 8) ||
        helper[0x20] != 0xd9 || AstRead16(helper+0x21) != helper_pc-46 ||
        helper[0x4e] != 0x79 || AstRead16(helper+0x4f) != helper_pc-38 ||
        helper[0x56] != 0x79 || AstRead16(helper+0x57) != helper_pc-22 ||
        helper[0x71] != 0xd9 || AstRead16(helper+0x72) != helper_pc-6) return false;
    memcpy(ast_sprites.helper_rooms, helper-46, 8);
    memcpy(ast_sprites.helper_screens, helper-6, 6);
    for (unsigned i=0; i<8; i++) {
      ast_sprites.helper_dx[i] = AstRead16(helper-38+2*i);
      ast_sprites.helper_dy[i] = AstRead16(helper-22+2*i);
    }
    {
    // D3 active wrapper, its relocated draw call and indoor dialogue table.
    const uint8 *helper_dispatch = rom + AstRomOffset(0x8691c5 + 2*0xd3);
    unsigned active_wrap = AstRead16(helper_dispatch);
    if (active_wrap < 0x8000 || active_wrap > 0xfffb) return false;
    const uint8 *aw = rom + AstRomOffset(0x860000 | active_wrap);
    if (aw[0] != 0x22 || aw[3] != 0x9f || aw[4] != 0x60) return false;
    unsigned active_pc = AstRead16(aw+1);
    if (active_pc < 0x8030 || active_pc > 0xfa00) return false;
    const uint8 *act = rom + AstRomOffset(0x9f0000 | active_pc);
    if (memcmp(act, "\x8b\x4b\xab\x20", 4) || AstRead16(act+4) != active_pc+8 ||
        act[8] != 0x20 || act[20] != 0x7c) return false;
    unsigned draw_pc = AstRead16(act+9);
    if (draw_pc < 0x8030 || draw_pc > 0xffae) return false;
    const uint8 *draw_helper = rom + AstRomOffset(0x9f0000 | draw_pc);
    if (memcmp(draw_helper, "\xa5\x1a\x29\x03\xd0\x0d\x22\x13\xdc\x86", 10) ||
        draw_helper[35] != 0x69 || AstRead16(draw_helper+36) != draw_pc-48 ||
        draw_helper[64] != 0xbd || AstRead16(draw_helper+65) != draw_pc-16 ||
        draw_helper[76] != 0x1d || AstRead16(draw_helper+77) != draw_pc-8) return false;
    memcpy(ast_sprites.helper_draw, draw_helper-48, 32);
    memcpy(ast_sprites.helper_head_tile, draw_helper-16, 8);
    memcpy(ast_sprites.helper_head_flip, draw_helper-8, 8);
    unsigned table = AstRead16(act+21);
    if (table < 0x8000 || table > 0xfff4) return false;
    const uint8 *tab = rom + AstRomOffset(0x9f0000 | table);
    unsigned idle_pc = AstRead16(tab);
    if (idle_pc < 0x8004 || idle_pc > 0xff80) return false;
    const uint8 *idle = rom + AstRomOffset(0x9f0000 | idle_pc);
    if (idle[9] != 0xb9 || AstRead16(idle+10) != idle_pc-4 ||
        idle[13] != 0xb9 || AstRead16(idle+14) != idle_pc-2) return false;
    for (unsigned i=0;i<2;i++) ast_sprites.helper_active_message[i] = (idle-4)[i] | (idle-2)[i]<<8;
    if (idle_pc < 0x8047 || idle[46] != 0xd9 || idle[63] != 0xb9 || idle[69] != 0xb9 ||
        idle[75] != 0xb9 || idle[81] != 0xb9) return false;
    unsigned limit_pc = AstRead16(idle+47);
    if (limit_pc < 0x8000 || limit_pc > 0xffe0) return false;
    const uint8 *limits = rom + AstRomOffset(0x9f0000 | limit_pc);
    if (AstRead16(idle+64) != AstRead16(idle+47)+4 ||
        AstRead16(idle+70) != AstRead16(idle+47)+11 || AstRead16(idle+76) != AstRead16(idle+47)+18 ||
        AstRead16(idle+82) != AstRead16(idle+47)+25) return false;
    memcpy(ast_sprites.helper_capacity_limit, limits, 4);
    memcpy(ast_sprites.helper_capacity, limits+4, 7);
    memcpy(ast_sprites.helper_offer_index, limits+11, 7);
    memcpy(ast_sprites.helper_arrow_refill, limits+18, 7);
    memcpy(ast_sprites.helper_bomb_refill, limits+25, 7);
    unsigned offer_pc = AstRead16(tab+2), pay_pc = AstRead16(tab+4), max_pc = AstRead16(tab+6);
    if (offer_pc < 0x8008 || offer_pc > 0xffe5 || pay_pc < 0x8008 || pay_pc > 0xffaf ||
        max_pc < 0x8004 || max_pc > 0xffe0) return false;
    const uint8 *offer = rom + AstRomOffset(0x9f0000 | offer_pc);
    const uint8 *pay = rom + AstRomOffset(0x9f0000 | pay_pc);
    const uint8 *max_msg = rom + AstRomOffset(0x9f0000 | max_pc);
    if (offer[9]!=0xb9 || AstRead16(offer+10)!=offer_pc-8 || offer[13]!=0xb9 || AstRead16(offer+14)!=offer_pc-4 ||
        pay[16]!=0xb9 || AstRead16(pay+17)!=pay_pc-8 || pay[20]!=0xb9 || AstRead16(pay+21)!=pay_pc-7 ||
        max_msg[16]!=0xb9 || AstRead16(max_msg+17)!=max_pc-4 || max_msg[20]!=0xb9 || AstRead16(max_msg+21)!=max_pc-2)
      return false;
    for (unsigned i=0;i<4;i++) {
      ast_sprites.helper_offer_message[i] = (offer-8)[i] | (offer-4)[i]<<8;
      ast_sprites.helper_price[i] = AstRead16(pay-8+2*i);
    }
    for (unsigned i=0;i<2;i++) ast_sprites.helper_max_message[i] = (max_msg-4)[i] | (max_msg-2)[i]<<8;

    }
    // Original $9E:DAA1/$DAD5 shared initializer and release operands.
    const uint8 *bee = rom + AstRomOffset(0x9edaa1);
    const uint8 *release = rom + AstRomOffset(0x9edb1b);
    if (bee[7] != 0x29 || bee[10] != 0xbd || bee[31] != 0xbd ||
        release[8] != 0xbd || release[21] != 0xbd) return false;
    unsigned bd = AstRead16(bee+11), bv = AstRead16(bee+32), rv = AstRead16(release+9);
    if (bd<0x8000 || bd>0xfffc || bv<0x8000 || bv>0xfff8 || rv<0x8000 || rv>0xfff8) return false;
    memcpy(ast_sprites.bee_spawn_delay, rom+AstRomOffset(0x9e0000|bd),4);
    memcpy(ast_sprites.bee_spawn_vel, rom+AstRomOffset(0x9e0000|bv),8);
    memcpy(ast_sprites.bee_release_vel, rom+AstRomOffset(0x9e0000|rv),8);
    // Original $86:CE2E uses a per-type index and character table.
    const uint8 *draw = rom + AstRomOffset(0x86ce2e);
    if (draw[40]!=0xb9 || draw[48]!=0xb9) return false;
    unsigned ix=AstRead16(draw+41), ch=AstRead16(draw+49);
    if (ix<0x8000 || ix>0xff4d || ch<0x8000 || ch>0xfefe) return false;
    unsigned i=rom[AstRomOffset(0x860000|ix)+0xb2];
    memcpy(ast_sprites.bee_body,rom+AstRomOffset(0x860000|ch)+i,2);
    const uint8 *target=rom+AstRomOffset(0x9edd73);
    if (target[10]!=0x79) return false;
    unsigned to=AstRead16(target+11);
    if (to<0x8000 || to>0xfffc) return false;
    memcpy(ast_sprites.bee_target_offset,rom+AstRomOffset(0x9e0000|to),4);
    const uint8 *limit=rom+AstRomOffset(0x9edd3e);
    unsigned bl=AstRead16(limit+1);
    if (limit[0]!=0xd9 || bl<0x8000 || bl>0xfffe) return false;
    memcpy(ast_sprites.bee_attack_limit,rom+AstRomOffset(0x9e0000|bl),2);
    // Original $A1 is the attendant, not ALTTP's Freezor. Resolve its
    // relocated bank block via the bank-86 preparation wrapper.
    const uint8 *att_wrap = rom + AstRomOffset(0x868f8b);
    if (memcmp(att_wrap, "\x8b\xa9\x9f\x48\xab\x22", 6) || att_wrap[8] != 0x9f) return false;
    unsigned att_pc = AstRead16(att_wrap + 6);
    if (att_pc < 0x8000 || att_pc > 0xfbaf) return false;
    const uint8 *att = rom + AstRomOffset(0x9f0000 | att_pc);
    if (memcmp(att, "\x8b\x4b\xab\x20", 4) || AstRead16(att+4) != att_pc+8 ||
        memcmp(att+0x6a,"\x8b\x4b\xab\x20",4) || AstRead16(att+0x6e) != att_pc+0x72 ||
        memcmp(att+0x436,"\xa9\x02\x85\x06\x64\x07\xbd\xc0\x0d\x0a\x0a\x0a\x0a\x69",14) ||
        (att[0x444] | att[0x448]<<8) != att_pc+0x336) return false;
    memcpy(ast_sprites.attendant_draw, att+0x336, sizeof ast_sprites.attendant_draw);
    memcpy(ast_sprites.attendant_idle_graphics, att+0x165, 2);
    const unsigned att_positions[] = {0xe8,0x2cf};
    for (unsigned i=0;i<2;i++) {
      const uint8 *p=att+att_positions[i];
      if (p[0]!=0xa9 || p[5]!=0xa9 || p[10]!=0xa9 || p[15]!=0xa9) return false;
      ast_sprites.attendant_hidden_y[i]=p[1]|p[6]<<8;
      ast_sprites.attendant_hidden_x[i]=p[11]|p[16]<<8;
    }
    const unsigned att_msgs[]={0x137,0x14a,0x156,0x15c};
    for(unsigned i=0;i<4;i++) {
      const uint8 *p=att+att_msgs[i];
      if(p[0]!=0xa9 || p[2]!=0xa0) return false;
      ast_sprites.attendant_message[i]=p[1]|p[3]<<8;
    }
    // Original $86:B51C -> $85:B385 dispatch slot $51; draw at $85:B5B1.
    const uint8 *armos = rom + AstRomOffset(0x85b5b1);
    if (memcmp(armos, "\xbd\x80\x0d\xd0\x03\x20\xd8\xde\xc2\x20\xa9", 11) ||
        memcmp(armos + 13, "\x85\x08\xe2\x20\xa9\x02\x20", 7)) return false;
    unsigned armos_data = AstRead16(armos + 11);
    if (armos_data < 0x8000 || armos_data > 0xfff0) return false;
    const uint8 *tiles = rom + AstRomOffset(0x850000 | armos_data);
    for (unsigned i = 0; i < 2; i++, tiles += 8) {
      int16 tx = AstRead16(tiles), ty = AstRead16(tiles + 2);
      if (tx < -128 || tx > 127 || ty < -128 || ty > 127 || tiles[7] > 3) return false;
      ast_sprites.armos_tiles[i] = (DrawMultipleData){tx, ty, AstRead16(tiles + 4), tiles[7]};
    }
    // Original ordinary Eyegore draw selects four records per animation.
    const uint8 *eye = rom + AstRomOffset(0x9ec8d5);
    if (memcmp(eye, "\xa9\x00\xeb\xbd\xc0\x0d\xc2\x20\x0a\x0a\x0a\x0a\x0a\x69", 14) ||
        memcmp(eye+16, "\x85\x08\xe2\x20\xa9\x04\x20", 7)) return false;
    unsigned eye_data = AstRead16(eye+14);
    if (eye_data < 0x8000 || eye_data > 0x10000 - 48*8) return false;
    const uint8 *eye_tiles = rom + AstRomOffset(0x9e0000 | eye_data);
    for (unsigned i = 0; i < 48; i++, eye_tiles += 8) {
      int16 tx = AstRead16(eye_tiles), ty = AstRead16(eye_tiles+2);
      if (tx < -128 || tx > 127 || ty < -128 || ty > 127 || eye_tiles[7] > 3) return false;
      ast_sprites.eyegore_tiles[i] = (DrawMultipleData){tx,ty,AstRead16(eye_tiles+4),eye_tiles[7]};
    }
    // Both original Octorok types use the relocated prep body at $86:8E9A.
    const uint8 *ow = rom + AstRomOffset(0x868e9a);
    if (ow[0] != 0x22 || ow[3] != 0x9f || ow[4] != 0x60) return false;
    unsigned oa = AstRead24(ow + 1);
    if ((oa & 65535) < 0x8000 || (oa & 65535) > 0xffe3) return false;
    const uint8 *octorok = rom + AstRomOffset(oa);
    if (memcmp(octorok, "\x8b\x4b\xab\xac\xff\x0f\xb9", 7) ||
        memcmp(octorok+9, "\x9d\x50\x0e\xb9", 4) ||
        memcmp(octorok+15, "\x9d\xd2\x0c\x22\xd7\xb9\x8d\x29\x7f\x9d\xf0\x0d\xab\x6b", 14)) return false;
    unsigned hp = AstRead16(octorok+7), dmg = AstRead16(octorok+13);
    if (hp < 0x8000 || hp > 0xfffe || dmg < 0x8000 || dmg > 0xfffe) return false;
    memcpy(ast_sprites.octorok_health, rom + AstRomOffset(0x9f0000 | hp), 2);
    memcpy(ast_sprites.octorok_damage, rom + AstRomOffset(0x9f0000 | dmg), 2);
    // Original $B5 prep/active bodies are relocated as a single bank block.
    static const unsigned rental_prep[] = {0x9852, 0x9e00, 0xa544, 0x9ff8};
    const uint8 *rental = rom + AstRomOffset(0x9f0000 | rental_prep[week-1]);
    if (memcmp(rental, "\x8b\x4b\xab\x20", 4) || AstRead16(rental+4) != rental_prep[week-1]+0xf || rental[6] != 0xab || rental[7] != 0x6b ||
        rental[0xb9] != 0x8b || rental[0xba] != 0x4b || rental[0xbb] != 0xab ||
        rental[0xbc] != 0x20 || AstRead16(rental+0xbd) != rental_prep[week-1]+0xc1 ||
        rental[0xc1] != 0xbd || rental[0xc4] != 0x22 ||
        rental[0x54] != 0xbd || AstRead16(rental+0x55) != rental_prep[week-1]+8 ||
        rental[0xa7] != 0xbd || AstRead16(rental+0xa8) != rental_prep[week-1]+11 ||
        rental[0x307] != 0xa9 || rental[0x363] != 0xa9 ||
        rental[0x318] != 0x69 || rental[0x31c] != 0xa9 ||
        (rental[0x319] | rental[0x31d]<<8) != rental_prep[week-1]+0x2e7 ||
        rental[0x370] != 0x69 || rental[0x374] != 0xa9 ||
        (rental[0x371] | rental[0x375]<<8) != rental_prep[week-1]+0x32b) return false;
    memcpy(ast_sprites.rental_sword, rental+8, 3);
    memcpy(ast_sprites.rental_shovel, rental+11, 4);
    // The draw tables precede their original indexed renderers.
    memcpy(ast_sprites.rental_draw_parent, rental+0x2e7, 32);
    memcpy(ast_sprites.rental_draw_offer, rental+0x32b, 56);
    ast_sprites.rental_message[0] = rental[0xd8] | rental[0xda] << 8;
    ast_sprites.rental_message[1] = rental[0xd9] | rental[0xdb] << 8;
    // Validate the actual immediate message operands, not ALTTP IDs.
    const unsigned msg_offsets[] = {0x156,0x1aa,0x1fe,0x25a,0x2d9,0x167};
    for (unsigned i=0; i<6; i++) {
      const uint8 *m = rental + msg_offsets[i];
      if (m[-1]!=0xa9 || m[1]!=0xa0) return false;
      ast_sprites.rental_message[i+2] = m[0] | m[2]<<8;
    }
    for (unsigned i=0; i<4; i++)
      ast_sprites.rental_shovel_feedback[i] = rental[0x238+(i/2)*4+i%2] | rental[0x23a+(i/2)*4+i%2]<<8;
    // The E9 prep wrapper is fixed, but its bank $9F target relocates per episode.
    const uint8 *pot = rom + AstRomOffset(0x86b5df);
    unsigned pp = AstRead16(pot + 1);
    if (pot[0] != 0x22 || pot[3] != 0x9f || pot[4] != 0x60 || pp < 0x8000 || pp > 0xfeb0) return false;
    pot = rom + AstRomOffset(0x9f0000 | pp);
    if (memcmp(pot, "\x8b\x4b\xab\x20", 4) || AstRead16(pot+4) != pp+12 || pot[6]!=0xab || pot[7]!=0x6b ||
        memcmp(pot+30, "\xad\xb2\x02\x4a\xaa\xaf\xef\xf2\x7e\x3d",10) || AstRead16(pot+40)!=pp+8) return false;
    if (pot[12]!=0x20 || AstRead16(pot+13)!=pp+0x3d || pot[15]!=0x20 || AstRead16(pot+16)!=pp+0x6e ||
        pot[18]!=0x20 || AstRead16(pot+19)!=pp+0x9f || memcmp(pot+21,"\xad\x10\x1e\xd0\x03\x20",6) ||
        AstRead16(pot+27)!=pp+0x10a || memcmp(pot+42,"\x85\x00\xfa\xa5\x00\xd0\x08\xad\x10\x1e\xf0\x03\x20",13) ||
        AstRead16(pot+55)!=pp+0xda || memcmp(pot+57,"\xfe\xa0\x0b\x60",4)) return false;
    memcpy(ast_sprites.potion_mask, pot+8, 4);
    const unsigned poff[] = {0x3d,0x6e,0x9f,0xda};
    for (unsigned i=0;i<4;i++) {
      const uint8 *q=pot+poff[i];
      if (memcmp(q,"\xa9\xe9\x22\x9c\xe8\x9d\xa9",7) || q[7]!=i+2 ||
          memcmp(q+11,"\xbd\x00\x0d\x38\xe9",5) || memcmp(q+17,"\x99\x00\x0d\xbd\x20\x0d\xe9",7) ||
          memcmp(q+25,"\x99\x20\x0d\xbd\x10\x0d",6) ||
          (q[31]!=0x18 && q[31]!=0x38) || (q[31]==0x18 ? q[32]!=0x69 || q[40]!=0x69 : q[32]!=0xe9 || q[40]!=0xe9) ||
          memcmp(q+34,"\x99\x10\x0d\xbd\x30\x0d",6) || memcmp(q+42,"\x99\x30\x0d",3)) return false;
      ast_sprites.potion_dy[i]=-(int16)(q[16] | q[24]<<8);
      ast_sprites.potion_dx[i]=(q[31]==0x18?1:-1)*(q[33] | q[41]<<8);
    }
    const uint8 *h=pot+0x10a;
    if (memcmp(h,"\xa9\xe9\x22\x9c\xe8\x9d\xa9\x06\x99\x80\x0e\xa9",12) || h[16]!=0xa9 || h[21]!=0xa9 || h[26]!=0xa9) return false;
    ast_sprites.potion_helper_y=h[12]|h[17]<<8;
    ast_sprites.potion_helper_x=h[22]|h[27]<<8;
    // The active wrapper follows the prep routine in every original episode.
    // Check the relocated operands of each deferred drawing routine before
    // copying its price-dependent records (8 bytes per OAM entry).
    if (pp > 0xf900 || memcmp(pot+0x149,"\x8b\x4b\xab\x20",4) ||
        AstRead16(pot+0x14d)!=pp+0x151 || memcmp(pot+0x151,"\xbd\x80\x0e\xc9\x06\xf0\x15\x9e\x90\x0d",10)) return false;
    const unsigned table_off[]={0x1fe,0x2cc,0x4a6};
    const unsigned draw_off[]={0x22e,0x304,0x4de};
    for (unsigned i=0;i<3;i++) {
      unsigned n=i==0?24:32;
      const uint8 *d=pot+draw_off[i];
      unsigned op=0;
      while (op<27 && !(d[op]==0x69 && d[op+2]==0x85 && d[op+3]==8 && d[op+4]==0xa9 && d[op+6]==0x69 && d[op+7]==0)) op++;
      if (op==27) return false;
      // ADC low/high address operands of the relocated data table.
      if (d[op]!=0x69 || d[op+1]!=(uint8)(pp+table_off[i]) ||
          d[op+4]!=0xa9 || d[op+5]!=(uint8)((pp+table_off[i])>>8)) return false;
      memcpy(ast_sprites.potion_draw[i][0],pot+table_off[i],n);
      memcpy(ast_sprites.potion_draw[i][1],pot+table_off[i]+n,24);
    }
    const uint8 *assistant=pot+0x5b6;
    if (memcmp(assistant,"\x8b\x4b\xab\xa9\x02\x85\x06\x64\x07\xbd\xc0\x0d\x0a\x0a\x0a\x0a\x69",17) ||
        assistant[17]!=(uint8)(pp+0x596) || memcmp(assistant+18,"\x85\x08\xa9",3) ||
        assistant[21]!=(uint8)((pp+0x596)>>8) || memcmp(assistant+22,"\x69\x00\x85\x09\x22\x38\xd6\x85\x22\x93\xcd\x86\xab\x6b",14)) return false;
    memcpy(ast_sprites.potion_assistant_draw,pot+0x596,32);
    // Original $85:EE43/EE47 selects separate message low/high tables.
    const uint8 *piece_msg = rom + AstRomOffset(0x85ee43);
    unsigned piece_lo = AstRead16(piece_msg + 1), piece_hi = AstRead16(piece_msg + 5);
    if (piece_msg[0] != 0xb9 || piece_msg[3] != 0xeb || piece_msg[4] != 0xb9 ||
        piece_lo < 0x8000 || piece_lo > 0xfffc || piece_hi < 0x8000 || piece_hi > 0xfffc) return false;
    for (unsigned i = 0; i < 4; i++)
      ast_sprites.heart_piece_message[i] = rom[AstRomOffset(0x850000 | piece_lo)+i] |
                                          rom[AstRomOffset(0x850000 | piece_hi)+i] << 8;
    // Original $86:8B2A shopkeeper prep: first matching room byte,
    // followed by the actual thirteen-entry handler directory.
    const uint8 *shop = rom + AstRomOffset(0x868b56);
    if (memcmp(shop, "\xa5\xa0\xa0\x00\xd9", 5) ||
        memcmp(shop + 7, "\xf0\x03\xc8\xd0\xf8\x98\x22\x01\x88\x80", 10)) return false;
    unsigned rooms = AstRead16(shop + 5);
    if (rooms < 0x8000 || rooms > 0xfff3) return false;
    memcpy(ast_sprites.shop_rooms, rom + AstRomOffset(0x860000 | rooms), 13);
    for (unsigned i = 0; i < 13; i++) {
      unsigned handler = AstRead16(shop + 17 + i*2);
      switch (handler) {
      case 0x8b81: case 0x8b92: case 0x8bab: case 0x8baf:
      case 0x8bb6: case 0x8bc1: case 0x8bda: case 0x8be0: break;
      default: return false;
      }
      ast_sprites.shop_prep[i] = handler;
    }
    // $9E:EE23 indexed signed X offsets, nine positions across three layouts.
    const uint8 *spawn = rom + AstRomOffset(0x9eee3b);
    if (spawn[0] != 0x7f || spawn[4] != 0x99 || spawn[7] != 0xa5 ||
        spawn[9] != 0x7f || AstRead24(spawn+10) != AstRead24(spawn+1)+1) return false;
    unsigned offsets = AstRead24(spawn+1);
    if ((offsets >> 16) != 0x9e || (offsets & 65535) < 0x8000 || (offsets & 65535) > 0xffee) return false;
    for (unsigned i = 0; i < 9; i++) ast_sprites.shop_item_x[i] = AstRead16(rom + AstRomOffset(offsets) + 2*i);
    // Original state $15 loads two three-word waypoint tables at $85:E82F.
    const uint8 *route = rom + AstRomOffset(0x85e82f);
    if (memcmp(route, "\xbd\x90\x0e\x0a\xa8\xc2\x20\xb9", 8) ||
        memcmp(route + 10, "\x8d\x62\x1e\xb9", 4) ||
        memcmp(route + 16, "\x8d\x64\x1e", 3)) return false;
    unsigned x = AstRead16(route + 8), y = AstRead16(route + 14);
    if (x < 0x8000 || x > 0xfffa || y < 0x8000 || y > 0xfffa) return false;
    for (unsigned i = 0; i < 3; i++) {
      ast_sprites.ending_elder_x[i] = AstRead16(rom + AstRomOffset(0x850000 | x) + 2*i);
      ast_sprites.ending_elder_y[i] = AstRead16(rom + AstRomOffset(0x850000 | y) + 2*i);
    }
    // Original Zelda state $13 uses a three-word pair at $85:F714/F71A;
    // state $14 indexes the four directions at $85:F766.
    const uint8 *walk = rom + AstRomOffset(0x85f70c);
    const uint8 *turn = rom + AstRomOffset(0x85f766);
    if (memcmp(walk, "\xbd\xb0\x0d\x0a\xa8\xc2\x20\xb9", 8) ||
        memcmp(walk + 10, "\x8d\x62\x1e\xb9", 4) ||
        memcmp(walk + 16, "\x8d\x64\x1e", 3) || turn[0] != 0xb9 ||
        memcmp(turn + 3, "\x9d\xe0\x0d", 3)) return false;
    x = AstRead16(walk + 8); y = AstRead16(walk + 14);
    unsigned dirs = AstRead16(turn + 1);
    if (x < 0x8000 || x > 0xfffa || y < 0x8000 || y > 0xfffa ||
        dirs < 0x8000 || dirs > 0xfffc) return false;
    for (unsigned i = 0; i < 3; i++) {
      ast_sprites.ending_zelda_x[i] = AstRead16(rom + AstRomOffset(0x850000 | x) + 2*i);
      ast_sprites.ending_zelda_y[i] = AstRead16(rom + AstRomOffset(0x850000 | y) + 2*i);
    }
    for (unsigned i = 0; i < 4; i++) {
      uint8 d = rom[AstRomOffset(0x850000 | dirs) + i];
      if (d >= 4) return false;
      ast_sprites.ending_zelda_direction[i] = d;
    }
    if (!AstConfigureCustomActors(rom)) return false;
    // Original $36 idle transaction selector, relocated with the actor.
    const uint8 *wrapper = rom + AstRomOffset(0x86b576);
    unsigned npc = AstRead24(wrapper+1);
    if (wrapper[0]!=0x22 || wrapper[4]!=0x60 || npc>>16!=0x9f ||
        (npc&65535)<0x8000 || (npc&65535)>0xfe00) return false;
    const uint8 *idle = rom + AstRomOffset(npc+0xc9);
    if (memcmp(idle,"\xbd\xf0\x0d\xf0\x04\xa9\x02\x80\x0e\x64\x00\xaf\x47\xf3\x7e\xc9\x01\xd0\x02\xe6\x00\xa5\x00\x22\x01\x88\x80",27) ||
        idle[0x5e]!=0x3d || idle[0x6a]!=0xb9 || idle[0x6e]!=0xb9 || idle[0x73]!=0x22) return false;
    unsigned maskaddr=AstRead16(idle+0x5f), ml=AstRead16(idle+0x6b), mh=AstRead16(idle+0x6f);
    unsigned message=AstRead24(idle+0x74);
    if (maskaddr<0x8000 || maskaddr>0xfffc || ml<0x8000 || ml>0xfffa || mh!=ml+3 ||
        message>>16!=0x9f || (message&65535)<0x8004 || (message&65535)>0xffc0) return false;
    const uint8 *call=rom+AstRomOffset(message);
    if (memcmp(call,"\x8d\xf0\x1c\x8c\xf1\x1c",6) || call[0x26]!=0xbf || AstRead24(call+0x27)!=message-4) return false;
    for(unsigned i=0;i<3;i++) ast_sprites.witch_message[i]=rom[AstRomOffset(0x9f0000|ml)+i]|rom[AstRomOffset(0x9f0000|mh)+i]<<8;
    memcpy(ast_sprites.witch_episode_mask,rom+AstRomOffset(0x9f0000|maskaddr),4);
    memcpy(ast_sprites.witch_facing,call-4,4);
    // Original Buzzblob draw reads its tile table via $86:CAC8.
    const uint8 *op = rom + AstRomOffset(0x86cac8);
    if (op[0] != 0xbd || AstRead16(op+1) != 0xca5f || op[3] != 0x91 || op[4] != 0x90) return false;
    memcpy(ast_sprites.buzzblob_chars, rom + AstRomOffset(0x86ca5f), sizeof(ast_sprites.buzzblob_chars));
    // Original $86:CA39 selects X, Y and hold time via three indexed operands.
    const uint8 *buzz = rom + AstRomOffset(0x86ca39);
    if (memcmp(buzz, "\x22\xd7\xb9\x8d\x29\x07\xa8", 7) || buzz[25] != 0x60) return false;
    static const unsigned buzz_dest[] = {0x0d50, 0x0d40, 0x0df0};
    for (unsigned i = 0; i < 3; i++) {
      const uint8 *p = buzz + 7 + 6*i;
      unsigned addr = AstRead16(p+1);
      if (p[0] != 0xb9 || p[3] != 0x9d || AstRead16(p+4) != buzz_dest[i] || addr < 0x8000 || addr > 0xfff8)
        return false;
      memcpy(ast_sprites.buzzblob_walk[i], rom + AstRomOffset(0x860000 | addr), 8);
    }
    // Original $85:9519 crab active and $85:9574 drawing routines.
    const uint8 *crab = rom + AstRomOffset(0x859519);
    if (memcmp(crab, "\x20\x74\x95\x20\xd6\xdd\x20\xf9\xdd", 9) ||
        memcmp(crab+0x19, "\x22\xd7\xb9\x8d\x29\x3f\x69\x20", 8)) return false;
    for (unsigned i=0;i<2;i++) {
      const uint8 *p=rom+AstRomOffset(0x859545)+6*i;
      unsigned addr=AstRead16(p+1);
      if (p[0]!=0xb9 || p[3]!=0x9d || AstRead16(p+4)!=(i?0x0d40:0x0d50) || addr<0x8000 || addr>0xfffc) return false;
      memcpy(ast_sprites.crab_walk[i],rom+AstRomOffset(0x850000|addr),4);
    }
    const uint8 *cx=rom+AstRomOffset(0x85958d), *cc=rom+AstRomOffset(0x8595ac), *cf=rom+AstRomOffset(0x8595b2);
    unsigned xa=AstRead16(cx+1), ca=AstRead16(cc+1), fa=AstRead16(cf+1);
    if (cx[0]!=0x7d || cc[0]!=0xbd || cf[0]!=0xbd || xa<0x8000 || xa>0xfff8 || ca<0x8000 || ca>0xfffc || fa<0x8000 || fa>0xfffc) return false;
    for (unsigned i=0;i<4;i++) ast_sprites.crab_x[i]=AstRead16(rom+AstRomOffset(0x850000|xa)+2*i);
    memcpy(ast_sprites.crab_chars,rom+AstRomOffset(0x850000|ca),4);
    memcpy(ast_sprites.crab_flags,rom+AstRomOffset(0x850000|fa),4);
    // Relocated original active Octorok body, reached by $86:C8C6.
    const uint8 *ow_active = rom + AstRomOffset(0x86c8c6);
    unsigned active = AstRead24(ow_active+1);
    if (ow_active[0]!=0x22 || ow_active[4]!=0x60 || active>>16!=0x9f ||
        (active&65535)<0x8018 || (active&65535)>0xfd1d) return false;
    const uint8 *oc = rom+AstRomOffset(active);
    unsigned base = active&65535;
    // Validate the relocated operands used by the shared native handler.
    if (memcmp(oc,"\x8b\x4b\xab\x20",4) || AstRead16(oc+4)!=base+14 ||
        oc[0x17]!=0xb9 || AstRead16(oc+0x18)!=base-24 ||
        oc[0x2f]!=0x19 || AstRead16(oc+0x30)!=base-4 ||
        oc[0x118]!=0xb9 || AstRead16(oc+0x119)!=base-16 ||
        oc[0x122]!=0xb9 || AstRead16(oc+0x123)!=base-20 ||
        oc[0x128]!=0xb9 || AstRead16(oc+0x129)!=base-16) return false;
    // Data immediately preceding the wrapper: directions, speeds, delay by type and flip flags.
    memcpy(ast_sprites.octorok_dir,oc-24,4);
    memcpy(ast_sprites.octorok_xvel,oc-20,4);
    memcpy(ast_sprites.octorok_yvel,oc-16,4);
    ast_sprites.octorok_delay[0]=oc[-8]; ast_sprites.octorok_delay[1]=oc[-6];
    memcpy(ast_sprites.octorok_flags,oc-4,4);
    // The mouth animation and stone constructor tables are selected by operands in the relocated body.
    if (oc[0x1be]!=0xb9 || AstRead16(oc+0x1bf)!=base+0x190 ||
        oc[0x1ed]!=0xb9 || AstRead16(oc+0x1ee)!=base+0x1a4 ||
        oc[0x1d9]!=0xb9 || AstRead16(oc+0x1da)!=base+0x1c5) return false;
    static const unsigned oc_ops[]={0x222,0x22a,0x233,0x23b,0x245,0x24b,0x2a9,0x2b6,0x2cc,0x2d2};
    static const unsigned oc_data[]={0x1f4,0x1f8,0x1fc,0x200,0x204,0x208,0x253,0x265,0x277,0x280};
    for(unsigned i=0;i<10;i++) {
      unsigned op=i<4 || i==6 || i==7 ? 0x7d : 0xbd;
      if(oc[oc_ops[i]]!=op || AstRead16(oc+oc_ops[i]+1)!=base+oc_data[i]) return false;
    }
    memcpy(ast_sprites.octorok_mouth[0],oc+0x190,20);
    memcpy(ast_sprites.octorok_mouth[1],oc+0x1a4,10);
    memcpy(ast_sprites.octorok_next,oc+0x1c5,4);
    for(unsigned i=0;i<4;i++) {
      ast_sprites.octorok_spit_x[i]=(int16)(oc[0x1f4+i] | oc[0x1f8+i]<<8);
      ast_sprites.octorok_spit_y[i]=(int16)(oc[0x1fc+i] | oc[0x200+i]<<8);
    }
    memcpy(ast_sprites.octorok_spit_xvel,oc+0x204,4);
    memcpy(ast_sprites.octorok_spit_yvel,oc+0x208,4);
    for(unsigned i=0;i<9;i++) {
      ast_sprites.octorok_draw_x[i]=(int16)AstRead16(oc+0x253+2*i);
      ast_sprites.octorok_draw_y[i]=(int16)AstRead16(oc+0x265+2*i);
    }
    memcpy(ast_sprites.octorok_draw_char,oc+0x277,9);
    memcpy(ast_sprites.octorok_draw_flags,oc+0x280,9);
    // Original giant Moldorm draw records, read from the actual operands.
    const unsigned moldorm_ops[] = {0x9dcbe2, 0x9dcc66};
    for (unsigned i = 0; i < 2; i++) {
      const uint8 *op = rom + AstRomOffset(moldorm_ops[i]);
      unsigned addr = AstRead16(op+1), n = i ? 8 : 16;
      if (op[0] != 0x69 || op[3] != 0x85 || op[4] != 8 || addr < 0x8000 || addr > 0x10000 - n*8) return false;
      DrawMultipleData *dst = i ? ast_sprites.moldorm_seg : ast_sprites.moldorm_head;
      const uint8 *record = rom + AstRomOffset(0x9d0000 | addr);
      for (unsigned j=0; j<n; j++, record+=8) {
        int16 x=AstRead16(record), y=AstRead16(record+2);
        if (x < -128 || x > 127 || y < -128 || y > 127 || record[7] > 3) return false;
        dst[j]=(DrawMultipleData){x,y,AstRead16(record+4),record[7]};
      }
    }
    const uint8 *explosion = rom + AstRomOffset(0x89cbb7);
    unsigned ex_addr = AstRead16(explosion+1);
    if (explosion[0]!=0x69 || explosion[3]!=0x85 || explosion[4]!=8 || ex_addr<0x8000 || ex_addr>0xff00) return false;
    const uint8 *ex_records = rom + AstRomOffset(0x890000|ex_addr);
    for (unsigned j=0; j<32; j++, ex_records+=8) {
      int16 x=AstRead16(ex_records), y=AstRead16(ex_records+2);
      if (x < -128 || x > 127 || y < -128 || y > 127 || ex_records[7]>3) return false;
      ast_sprites.boss_explosion[j]=(DrawMultipleData){x,y,AstRead16(ex_records+4),ex_records[7]};
    }
    const uint8 *eyes = rom + AstRomOffset(0x9dce1f);
    unsigned eye_addr = AstRead16(eyes+1);
    if (eyes[0]!=0xbd || eyes[3]!=0xc8 || eyes[4]!=0x91 || eye_addr<0x8000 || eye_addr>0xfff0) return false;
    memcpy(ast_sprites.moldorm_eyes,rom+AstRomOffset(0x9d0000|eye_addr),16);
    const uint8 *body=rom+AstRomOffset(0x86cd77);
    if(body[0]!=0xb9 || body[3]!=0x18 || body[4]!=0x7d || body[8]!=0xb9) return false;
    unsigned table=AstRead16(body+1), octorok_tiles=AstRead16(body+9);
    if(table<0x8000 || table>0xfff5 || octorok_tiles<0x8000 || octorok_tiles>0xfef9) return false;
    for(unsigned i=0;i<2;i++) {
      unsigned index=rom[AstRomOffset(0x860000|table)+8+i*2];
      if (index+octorok_tiles>0xfff8) return false;
      memcpy(ast_sprites.octorok_body[i],rom+AstRomOffset(0x860000|octorok_tiles)+index,8);
    }
    unsigned moldorm_index=rom[AstRomOffset(0x860000|table)+9];
    if (moldorm_index+octorok_tiles>0xfffe) return false;
    memcpy(ast_sprites.moldorm_body,rom+AstRomOffset(0x860000|octorok_tiles)+moldorm_index,2);
    unsigned stone_index=rom[AstRomOffset(0x860000|table)+12];
    ast_sprites.octorok_stone_body=rom[AstRomOffset(0x860000|octorok_tiles)+stone_index];
    const uint8 *stone=rom+AstRomOffset(0x86c955);
    if (stone[0x1d]!=0x7d || stone[0x2a]!=0x7d || stone[0x40]!=0xa9 || stone[0x45]!=0xbd) return false;
    unsigned stone_xa=AstRead16(stone+0x1e), stone_ya=AstRead16(stone+0x2b), sf=AstRead16(stone+0x46);
    if (stone_xa<0x8000 || stone_xa>0xffe0 || stone_ya<0x8000 || stone_ya>0xffe0 || sf<0x8000 || sf>0xfff0) return false;
    for (unsigned i=0;i<16;i++) {
      ast_sprites.octorok_stone_x[i]=(int16)AstRead16(rom+AstRomOffset(0x860000|stone_xa)+2*i);
      ast_sprites.octorok_stone_y[i]=(int16)AstRead16(rom+AstRomOffset(0x860000|stone_ya)+2*i);
    }
    ast_sprites.octorok_stone_crumble_char=stone[0x41];
    memcpy(ast_sprites.octorok_stone_flags,rom+AstRomOffset(0x860000|sf),16);
    // The original recoil routine indexes the mask with the whole positive
    // timer byte >> 2; include its actual adjacent ROM bytes as well.
    const uint8 *recoil = rom + AstRomOffset(0x86f1e7);
    if (memcmp(recoil, "\x4a\x4a\xa8\xa5\x1a\x39", 6)) return false;
    unsigned mask = AstRead16(recoil+6);
    if (mask < 0x8000 || mask > 0xffe0) return false;
    memcpy(ast_sprites.recoil_masks, rom + AstRomOffset(0x860000 | mask), sizeof(ast_sprites.recoil_masks));
    // The original non-damaging contact path at $86:E37D calls a relocated
    // box decoder; its offsets use (flags4 & 31) - 1, not ALTTP's index.
    const uint8 *contact = rom + AstRomOffset(0x86e391);
    unsigned hitbox = AstRead24(contact + 1);
    if (contact[0] != 0x22 || hitbox >> 16 != 0x9f || (hitbox & 0xffff) < 0x8016 ||
        (hitbox & 0xffff) > 0xffb9) return false;
    const uint8 *box = rom + AstRomOffset(hitbox);
    if (memcmp(box, "\x8b\x4b\xab\xbd\x70\x0f\x30\x3f\x5a\xbd\x60\x0f\x29\x1f\x3a\x0a\xa8\xbd\x10\x0d\x18\x79", 22) ||
        box[38] != 0x79 || box[61] != 0xb9) return false;
    // The original solicited-message decoder uses the second table half.
    if (memcmp(box-22,"\x8b\x4b\xab\xbd\x70\x0f\x30\x55\x5a\xbd\x60\x0f\x29\x1f\x3a\x0a\x18\x69\x3e\xa8\x80\x11",22)) return false;
    unsigned hx = AstRead16(box + 22), hy = AstRead16(box + 39), hs = AstRead16(box + 62);
    if (hx < 0x8000 || hx > 0xff84 || hy < 0x8000 || hy > 0xff84 || hs < 0x8000 || hs > 0xff84) return false;
    memcpy(ast_sprites.barrier_x, rom + AstRomOffset(0x9f0000 | hx), 124);
    memcpy(ast_sprites.barrier_y, rom + AstRomOffset(0x9f0000 | hy), 124);
    memcpy(ast_sprites.barrier_size, rom + AstRomOffset(0x9f0000 | hs), 124);
    // Relocated original effect route operands, two four-point routes.
    static const unsigned effect_move[] = {0x9fe474,0x9fea36,0x9ff166,0x9fec1a};
    const uint8 *move = rom + AstRomOffset(effect_move[week-1]);
    if (memcmp(move,"\xbd\x80\x0e\x18\x7d\x90\x0d\x0a\x0a\xa8\xc2\x20\xb9",13) || memcmp(move+15,"\x8d\x62\x1e\xb9",4)) return false;
    unsigned ex=AstRead16(move+13), ey=AstRead16(move+19);
    if(ex<0x8000||ex>0xffe0||ey!=ex+2) return false;
    for(unsigned i=0;i<8;i++) {
      ast_sprites.ending_effect_x[i]=AstRead16(rom+AstRomOffset(0x9f0000|ex)+4*i);
      ast_sprites.ending_effect_y[i]=AstRead16(rom+AstRomOffset(0x9f0000|ey)+4*i);
    }
    const uint8 *spark=rom+AstRomOffset(0x858087);
    if (memcmp(spark,"\xa5\x1a\x29\x03\xd0\xf1\xda\x9b\x22",9) || spark[15]!=0xbf || spark[21]!=0xbf) return false;
    unsigned so=AstRead24(spark+16), sh=AstRead24(spark+22);
    if(so>>16!=0x85||sh!=so+4||(so&0xffff)<0x8000||(so&0xffff)>0xfff8) return false;
    memcpy(ast_sprites.ending_sparkle_offset,rom+AstRomOffset(so),8);
    const uint8 *sword=rom+AstRomOffset(0x858e0c);
    if(sword[9]!=0x7d||sword[17]!=0x7d||sword[23]!=0xbd) return false;
    unsigned sx=AstRead16(sword+10),sy=AstRead16(sword+18),sc=AstRead16(sword+24);
    if(sx<0x8000||sx>0xfff4||sy!=sx+4||sc!=sx+8) return false;
    memcpy(ast_sprites.ending_sword_draw,rom+AstRomOffset(0x850000|sx),12);
    const uint8 *ss=rom+AstRomOffset(0x89925f);
    if(memcmp(ss,"\xa5\x1a\x29\x07\xd0\x2f\xa0\x01\xa9\x49",10)||ss[31]!=0xbf||ss[38]!=0xbf) return false;
    unsigned sp=AstRead24(ss+32),sq=AstRead24(ss+39);
    if(sp>>16!=0x89||sq!=sp+4||(sp&0xffff)<0x8000||(sp&0xffff)>0xfff8) return false;
    memcpy(ast_sprites.ending_sword_sparkle,rom+AstRomOffset(sp),8);
    const uint8 *allocate=rom+AstRomOffset(0x899f66);
    if(allocate[38]!=0xbf) return false;
    unsigned ap=AstRead24(allocate+39);
    if(ap>>16!=0x88||(ap&0xffff)<0x8000||(ap&0xffff)>0xffb6) return false;
    ast_sprites.ending_sword_pflags=rom[AstRomOffset(ap)+0x49];
    const uint8 *effect=rom+AstRomOffset(0x88d04b);
    if(effect[75]!=0xbf) return false;
    unsigned eo=AstRead24(effect+76);
    if(eo>>16!=0x88||(eo&0xffff)<0x8000||(eo&0xffff)>0xfff8) return false;
    for(unsigned i=0;i<4;i++)ast_sprites.ending_sword_effect_oam[i]=AstRead16(rom+AstRomOffset(eo)+i*2);
    // $88:CF97: animation phase selects a group of packed six-byte OAM records.
    const uint8 *burst=rom+AstRomOffset(0x88cf97);
    if(burst[98]!=0xb9||burst[107]!=0xb9||burst[113]!=0xb9||
        burst[123]!=0xbd||burst[132]!=0xbd||burst[146]!=0xbd) return false;
    unsigned record_base=AstRead16(burst+124);
    if(record_base<0x8000||record_base>0xfff9||AstRead16(burst+133)!=record_base+2||
        AstRead16(burst+147)!=record_base+4) return false;
    unsigned phases=AstRead16(burst+99),groups=AstRead16(burst+108),counts=AstRead16(burst+114);
    if(phases<0x8000||phases>0xffcc||groups<0x8000||groups>0xfff2||counts<0x8000||counts>0xfff9) return false;
    const uint8 *phase_table=rom+AstRomOffset(0x880000|phases);
    const uint8 *group_table=rom+AstRomOffset(0x880000|groups);
    const uint8 *count_table=rom+AstRomOffset(0x880000|counts);
    for(unsigned i=0;i<0x34;i++) {
      unsigned group=phase_table[i];if(group>=7||count_table[group]>=8) return false;
      unsigned offset=AstRead16(group_table+group*2);
      unsigned n=count_table[group]+1;
      if(offset>0x10000-record_base-n*6) return false;
      const uint8 *records=rom+AstRomOffset(0x880000|record_base)+offset;
      ast_sprites.ending_burst_count[i]=n;
      for(unsigned j=0;j<n;j++)for(unsigned k=0;k<3;k++)
        ast_sprites.ending_burst_draw[i][j][k]=AstRead16(records+6*j+2*k);
    }
  }
  if (!restored) {
    // Original secret spawn uses Y=secret code and five indexed tables.
    // The final random choice (23) aliases a zero item and never spawns.
    static const unsigned operands[] = {0x8296, 0x82a4, 0x82b9, 0x82aa, 0x82b0};
    const uint8 *bank = rom + AstRomOffset(0x868000);
    for (unsigned i = 0; i < 5; i++) {
      const uint8 *op = bank + (operands[i] & 0x7fff);
      if (op[0] != (i == 0 ? 0xb9 : i == 2 ? 0x7d : 0xbd)) return false;
      unsigned addr = AstRead16(op+1);
      if (addr < 0x8000 || addr > 0xffff-23) return false;
      for (unsigned j=0;j<23;j++) ast_sprites.secret[i][j] = bank[addr-0x8000+j+1];
    }
    if (ast_sprites.secret[0][22]) return false;
    // Original outdoor alternate-secret operands and common terrain tables.
    const uint8 *sub = rom + AstRomOffset(0x9afb52);
    if (sub[0] != 0x8b || sub[3] != 0x22 ||
        rom[AstRomOffset(0x9afb97)] != 0xbd || rom[AstRomOffset(0x9afb9a)] != 0x39 ||
        rom[AstRomOffset(0x9afb9f)] != 0xb9) return false;
    unsigned subst = AstRead16(rom + AstRomOffset(0x9afb98));
    unsigned mask = AstRead16(rom + AstRomOffset(0x9afb9b));
    unsigned item = AstRead16(rom + AstRomOffset(0x9afba0));
    if (subst < 0x8000 || subst > 0xffc0 || mask < 0x8000 || mask > 0xfff0 ||
        item < 0x8000 || item > 0xfff0) return false;
    memcpy(ast_sprites.secret_subst, rom + AstRomOffset(0x9a0000 | subst), 64);
    memcpy(ast_sprites.secret_mask, rom + AstRomOffset(0x9a0000 | mask), 16);
    memcpy(ast_sprites.secret_item, rom + AstRomOffset(0x9a0000 | item), 16);
    if (bank[0x1ab] != 0xb9 || bank[0x5395] != 0xb9) return false;
    unsigned flags = AstRead16(bank + 0x1ac), sfx = AstRead16(bank + 0x5396);
    if (flags < 0x8000 || flags > 0xfff7 || sfx < 0x8000 || sfx > 0xfff7) return false;
    memcpy(ast_sprites.terrain_flags, bank + flags - 0x8000, 9);
    memcpy(ast_sprites.terrain_sfx, bank + sfx - 0x8000, 9);
  }
  memcpy(ast_sprites.bank9,b,32768);
  ast_sprites.week=week; ast_sprites.weather_hook=hook; ast_sprites.enabled=true;
  return true;
}
static const uint8 *AstDungeonList(unsigned room) {
  if(room>=144) abort();
  return ast_sprites.bank9+ast_sprites.dungeon[room];
}
static const uint8 *AstOverworldList(unsigned area) {
  if(area>=64 && (area<128 || area>=144)) abort();
  unsigned table=0;
  if(!AstRead16(g_ram+0x2b2) && AstRead16(g_ram+0x1e00)) table=1;
  else {
    if(ast_sprites.weather_hook && (!g_ram[0x410] || (g_ram[0x410]==8 && g_ram[0xc21f]==8))) {
      unsigned m=g_ram[0x1ffff], v=0;
      if(ast_sprites.week==1) { if((m>=21&&m<=22)||(m>=30&&m<=32))v=1; if(m>=23&&m<=29)v=2; }
      else { if((m>=10&&m<=11)||(m>=17&&m<=20))v=1; if(m>=12&&m<=16)v=2; }
      g_ram[0x4db]=v;
    }
    if(AstRead16(g_ram+0x4db)==2)table=2;
  }
  return ast_sprites.bank9+ast_sprites.overworld[table][area>=128?area-64:area];
}
