// Original menu tables share the equipped HUD icon data, but use their own
// slot positions, Japanese name tiles and sword graphic table. No asset data
// is embedded in this source; resolve the original executable operands.
static uint16 ast_menu_pos[15], ast_menu_names[15][16], ast_menu_bottle_names[9][16];
static uint16 ast_menu_powder_name[16], ast_menu_mirror_names[2][16];
static uint16 ast_menu_flute_names[2][16], ast_menu_bow_names[3][16];
static ItemBoxGfx ast_menu_swords[5];

static bool AstMenuConfigure(const uint8 *bank, unsigned delta) {
  struct Table { unsigned op; uint8 opcode; void *dst; size_t size; };
  const struct Table tables[] = {
    {0xd7b0,0xbc,ast_menu_pos,sizeof(ast_menu_pos)},
    {0xd93b,0xbd,ast_menu_names,sizeof(ast_menu_names)},
    {0xd841,0xbd,ast_menu_bottle_names,sizeof(ast_menu_bottle_names)},
    {0xd878,0xbd,ast_menu_powder_name,sizeof(ast_menu_powder_name)},
    {0xd8ae,0xbd,ast_menu_mirror_names,sizeof(ast_menu_mirror_names)},
    {0xd8e5,0xbd,ast_menu_flute_names,sizeof(ast_menu_flute_names)},
    {0xd91b,0xbd,ast_menu_bow_names,sizeof(ast_menu_bow_names)},
    {0xcf01,0xa9,ast_menu_swords,sizeof(ast_menu_swords)},
  };
  for (unsigned i=0;i<countof(tables);i++) {
    const struct Table *t = &tables[i];
    const uint8 *op = bank + t->op - 0x8000 - delta;
    unsigned addr = AstHudRead16(op+1);
    if (op[0]!=t->opcode || addr<0x8000 || addr>0x10000-t->size) return false;
    memcpy(t->dst, bank+addr-0x8000, t->size);
  }
  for (unsigned i=0;i<15;i++)
    if ((ast_menu_pos[i]&1) || ast_menu_pos[i]<0x1042 || ast_menu_pos[i]>0x177a) return false;
  return true;
}

static void AstMenuTile(unsigned addr, uint16 tile, bool backup) {
  assert(addr>=0x1000 && addr<0x1800 && !(addr&1));
  WORD(g_ram[addr])=tile;
  if (backup) WORD(g_ram[addr+0xb980])=tile;
}

static void AstMenuDrawIcon(unsigned addr, const ItemBoxGfx *icon) {
  static const unsigned offs[]={0,2,0x40,0x42};
  for(unsigned i=0;i<4;i++) if(icon->v[i]) AstMenuTile(addr+offs[i],icon->v[i],false);
}

// Original $8A:CCBC: the Y panel redraws its border in both tilemaps, while
// the interior and item icons are written only to the active menu tilemap.
static void AstMenuDrawItems(void) {
  if (!ast_hud_ready) Die("Original AST inventory not configured");
  AstMenuTile(0x1142,0x3cfb,true); AstMenuTile(0x1166,0x7cfb,true);
  AstMenuTile(0x1402,0xbcfb,true); AstMenuTile(0x1426,0xfcfb,true);
  for (unsigned y=0;y<10;y++) {
    AstMenuTile(0x1182+y*0x40,0x3cfc,true);
    AstMenuTile(0x11a6+y*0x40,0x7cfc,true);
    for (unsigned x=0;x<17;x++) AstMenuTile(0x1184+y*0x40+x*2,0x24f5,false);
  }
  for (unsigned x=0;x<17;x++) {
    AstMenuTile(0x1144+x*2,0x3cf9,true);
    AstMenuTile(0x1404+x*2,0xbcf9,true);
  }
  AstMenuTile(0x1184,0x3cf0,true); AstMenuTile(0x11c4,0x3cf1,true);
  AstMenuTile(0x1146,0x246e,true); AstMenuTile(0x1148,0x246f,true);
  for (unsigned i=0;i<15;i++) {
    unsigned item=g_ram[0xf340+i];
    if(i==2) item=item!=0;
    if(i==14) {
      if(item>4) Die("Invalid original AST bottle index");
      item=item?g_ram[0xf35b+item]:0;
    }
    if(item>=ast_hud_icon_counts[i]) Die("Invalid original AST menu item value");
    AstMenuDrawIcon(ast_menu_pos[i],&ast_hud_icons[i][item]);
  }
  if(overworld_map_state!=10) {
    unsigned sword=g_ram[0xf359];
    if(sword==255) sword=0;
    if(sword>=countof(ast_menu_swords)) Die("Invalid original AST sword value");
    AstMenuDrawIcon(0x15ec,&ast_menu_swords[sword]);
  }
}

// Original $8A:D7A5: copy selected icon, blinking cursor and description.
static void AstMenuDrawSelection(void) {
  unsigned slot=hud_cur_item;
  if(!ast_hud_ready || slot<1 || slot>15) Die("Invalid original AST menu selection");
  unsigned addr=ast_menu_pos[slot-1];
  AstMenuTile(0x11b2,WORD(g_ram[addr]),false);
  AstMenuTile(0x11b4,WORD(g_ram[addr+2]),false);
  AstMenuTile(0x11f2,WORD(g_ram[addr+0x40]),false);
  AstMenuTile(0x11f4,WORD(g_ram[addr+0x42]),false);
  if(timer_for_flashing_circle&16) {
    static const int16 offsets[]={-64,-62,-2,4,62,68,128,130,-66,-60,132,126};
    static const uint16 tiles[]={0x3c61,0x7c61,0x3c70,0x7c70,0xbc70,0xfc70,0xbc61,0xfc61,0x3c60,0x7c60,0xfc60,0xbc60};
    for(unsigned i=0;i<countof(offsets);i++) AstMenuTile(addr+offsets[i],tiles[i],false);
  }
  const uint16 *name=ast_menu_names[slot-1];
  unsigned value=g_ram[0xf33f+slot];
  if(slot==15 && value) {
    if(value>4) Die("Invalid original AST bottle index");
    unsigned content=g_ram[0xf35b+value];
    if(content<1 || content>countof(ast_menu_bottle_names)) Die("Invalid original AST bottle content");
    name=ast_menu_bottle_names[content-1];
  } else if(slot==8 && value==2) name=ast_menu_powder_name;
  else if(slot==10 && value) {
    if(value>2) Die("Invalid original AST mirror value");
    name=ast_menu_mirror_names[value-1];
  } else if(slot==5 && value>=2) {
    if(value>3) Die("Invalid original AST flute value");
    name=ast_menu_flute_names[value-2];
  } else if(slot==1 && value>=2) {
    if(value>4) Die("Invalid original AST bow value");
    name=ast_menu_bow_names[value-2];
  }
  memcpy(g_ram+0x122c,name,16); memcpy(g_ram+0x126c,name+8,16);
}

// Original $8A:C759/C762/C76B/C780. Horizontal movement traverses all
// fifteen slots; vertical movement wraps in the same five-column grid.
static void AstMenuMoveSelection(int delta) {
  if(hud_cur_item<1 || hud_cur_item>15) Die("Invalid original AST menu selection");
  unsigned n=delta==5 || delta==-5 ? 3 : 15;
  while(n--) {
    hud_cur_item=(hud_cur_item-1+15+delta)%15+1;
    if(g_ram[0xf33f+hud_cur_item]) return;
  }
  Die("Invalid original AST inventory column without selectable item");
}

static void AstMenuQueueUpload(void) {
  nmi_subroutine_index=1;
  BYTE(nmi_load_target_addr)=0x22;
}

static void AstMenuNormal(void) {
  timer_for_flashing_circle++;
  if(!(joypad1H_last&kJoypadH_AnyDir)) BYTE(hud_tmp1)=0;
  if(filtered_joypad_L&0x30) {
    sound_effect_2=17; overworld_map_state=13; return;
  }
  if(filtered_joypad_H&kJoypadH_Start) {
    overworld_map_state=5; sound_effect_2=18; return;
  }
  if(!BYTE(hud_tmp1)) {
    unsigned old=hud_cur_item;
    if(old<1 || old>15) Die("Invalid original AST menu selection");
    // The original reads the second controller's filtered low byte for
    // its item-discard operation, not the primary controller's R button.
    bool changed=true;
    if(g_ram[0xf7]&0x10) Die("Unsupported original AST inventory debug discard");
    else if(filtered_joypad_H&kJoypadH_Up) AstMenuMoveSelection(-5);
    else if(filtered_joypad_H&kJoypadH_Down) AstMenuMoveSelection(5);
    else if(filtered_joypad_H&kJoypadH_Left) AstMenuMoveSelection(-1);
    else if(filtered_joypad_H&kJoypadH_Right) AstMenuMoveSelection(1);
    else changed=false;
    if(changed) {
      BYTE(hud_tmp1)=filtered_joypad_H;
      if(hud_cur_item!=old) {timer_for_flashing_circle=16;sound_effect_2=32;}
    }
  }
  AstMenuDrawItems(); AstMenuDrawSelection();
  if(hud_cur_item==15) overworld_map_state=7;
  AstMenuQueueUpload();
}
