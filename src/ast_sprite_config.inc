/* Included by sprite.c. AST34/41 corpus layout; configuration owns copied data. */
static struct {
  bool enabled;
  unsigned week;
  bool weather_hook;
  uint8 (*counter_sample)(void *);
  void *counter_context;
  uint8 props[8][243], bank9[32768], damage[0x800], buzzblob_chars[18];
  uint8 buzzblob_walk[3][8], recoil_masks[32];
  uint8 secret[5][23];
  uint8 event_actor_home[4], event_actor_mask[4], event_actor_location[32], event_actor_indoors[32];
  uint8 event_actor_prep_gfx, event_actor_active_gfx, event_actor_active_delay;
  uint16 dungeon[144], overworld[3][80];
  uint16 ending_elder_x[3], ending_elder_y[3];
  uint16 ending_zelda_x[3], ending_zelda_y[3];
  uint8 ending_zelda_direction[4];
  uint8 witch_stir[128], witch_body[24], witch_face[16];
  uint8 barrier_x[62], barrier_y[62], barrier_size[62];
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
    // Original $9F:9E52 uses three separate packed OAM tables.
    static const unsigned witch_draw[] = {0x9f9e52, 0x9fa400, 0x9fab44, 0x9fa5f8};
    const uint8 *draw = rom + AstRomOffset(witch_draw[week-1]) + 0x43;
    if (draw[0] != 0xbd || draw[0x3f] != 0xbd || draw[0x7b] != 0xbd) return false;
    unsigned stir = AstRead16(draw + 1), body = AstRead16(draw + 0x40), face = AstRead16(draw + 0x7c);
    if (stir < 0x8000 || stir > 0xff80 || body < 0x8000 || body > 0xffe8 ||
        face < 0x8000 || face > 0xfff0) return false;
    memcpy(ast_sprites.witch_stir, rom + AstRomOffset(0x9f0000 | stir), 128);
    memcpy(ast_sprites.witch_body, rom + AstRomOffset(0x9f0000 | body), 24);
    memcpy(ast_sprites.witch_face, rom + AstRomOffset(0x9f0000 | face), 16);
    if (!AstConfigureCustomActors(rom)) return false;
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
    if (contact[0] != 0x22 || hitbox >> 16 != 0x9f || (hitbox & 0xffff) < 0x8000 ||
        (hitbox & 0xffff) > 0xffb9) return false;
    const uint8 *box = rom + AstRomOffset(hitbox);
    if (memcmp(box, "\x8b\x4b\xab\xbd\x70\x0f\x30\x3f\x5a\xbd\x60\x0f\x29\x1f\x3a\x0a\xa8\xbd\x10\x0d\x18\x79", 22) ||
        box[38] != 0x79 || box[61] != 0xb9) return false;
    unsigned hx = AstRead16(box + 22), hy = AstRead16(box + 39), hs = AstRead16(box + 62);
    if (hx < 0x8000 || hx > 0xffc2 || hy < 0x8000 || hy > 0xffc2 || hs < 0x8000 || hs > 0xffc2) return false;
    memcpy(ast_sprites.barrier_x, rom + AstRomOffset(0x9f0000 | hx), 62);
    memcpy(ast_sprites.barrier_y, rom + AstRomOffset(0x9f0000 | hy), 62);
    memcpy(ast_sprites.barrier_size, rom + AstRomOffset(0x9f0000 | hs), 62);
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
