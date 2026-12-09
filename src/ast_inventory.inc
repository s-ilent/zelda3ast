// Original menu tables share the equipped HUD icon data, but use their own
// slot positions, Japanese name tiles and sword graphic table. No asset data
// is embedded in this source; resolve the original executable operands.
static uint16 ast_menu_pos[15], ast_menu_names[15][16], ast_menu_bottle_names[9][16];
static uint16 ast_menu_powder_name[16], ast_menu_mirror_names[2][16];
static uint16 ast_menu_flute_names[2][16], ast_menu_bow_names[3][16];
static ItemBoxGfx ast_menu_swords[5];
static uint16 ast_menu_episode_score[4];
static uint16 ast_menu_description[2][8], ast_menu_abilities[12][10], ast_menu_glove_labels[3][10];
static uint16 ast_menu_progress[8][10], ast_menu_progress_empty[10], ast_menu_progress_pos[8];
static uint16 ast_menu_equipment_label[2][8], ast_menu_comparison_pos[26], ast_menu_comparison_icon[26];
static uint8 ast_menu_comparison_items[4][26], ast_menu_progress_available[4][8], ast_menu_comparison_glove[4], ast_menu_comparison_health[4];
// Contiguous original menu graphics tables, including comparison-only icons.
static uint8 ast_menu_panel_icons[0xe4e2-0xe22a];
static unsigned ast_menu_table_delta;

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
  // Read the original panel data, not ALTTP's item/ability graphics.
  // These contiguous regions are referenced by the original drawing routines.
  #define MENU_DATA(a, dst) memcpy(dst, bank+(a)-0x8000-delta, sizeof(dst))
  MENU_DATA(0xcf0c,ast_menu_description);
  MENU_DATA(0xe51e,ast_menu_abilities);
  MENU_DATA(0xe4e2,ast_menu_glove_labels);
  MENU_DATA(0xd477,ast_menu_progress);
  MENU_DATA(0xd517,ast_menu_progress_empty);
  MENU_DATA(0xd52b,ast_menu_progress_pos);
  MENU_DATA(0xd96e,ast_menu_equipment_label);
  MENU_DATA(0xd25e,ast_menu_comparison_pos);
  MENU_DATA(0xd292,ast_menu_comparison_icon);
  MENU_DATA(0xd1ee,ast_menu_comparison_items);
  MENU_DATA(0xef03,ast_menu_progress_available);
  MENU_DATA(0xd2c6,ast_menu_comparison_glove);
  MENU_DATA(0xeeff,ast_menu_comparison_health);
  MENU_DATA(0xe22a,ast_menu_panel_icons);
  #undef MENU_DATA
  ast_menu_table_delta=delta;
  // Original footer reads a long-pointer table, one score per episode.
  const uint8 *score = bank + 0xd6cc - 0x8000 - delta;
  unsigned addr = AstHudRead16(score+1);
  if (score[0]!=0xb9 || addr<0x8000 || addr>0xfff4) return false;
  for (unsigned i=0;i<4;i++) {
    const uint8 *entry=bank+addr-0x8000+i*3;
    ast_menu_episode_score[i]=AstHudRead16(entry);
    if (entry[2]!=0x7e || ast_menu_episode_score[i]>0xfffd) return false;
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

// Original $8A:C6EF: select a currently owned item after the slide-down.
static void AstMenuChooseNextMode(void) {
  if (!Hud_HaveAnyItems()) {
    if (filtered_joypad_H) overworld_map_state=5;
    return;
  }
  if (hud_cur_item>15) Die("Invalid original AST menu selection");
  if (!g_ram[0xf33f+hud_cur_item]) {
    if (!hud_cur_item) hud_cur_item=15;
    AstMenuMoveSelection(1);
  }
  AstMenuDrawSelection();
  overworld_map_state=hud_cur_item==15?10:4;
  AstMenuQueueUpload();
}

// Original $8A:CA23. Preserve the border and update only the bottle interior.
static void AstMenuDrawBottleSelection(void) {
  unsigned bottle=g_ram[0xf34e];
  if (hud_cur_item!=15 || bottle<1 || bottle>4 || !g_ram[0xf35b+bottle])
    Die("Invalid original AST bottle selection");
  for (unsigned y=0;y<17;y++)
    for (unsigned x=0;x<8;x++) AstMenuTile(0x132c+y*0x40+x*2,0x24f5,false);
  for (unsigned i=0;i<4;i++) {
    unsigned value=g_ram[0xf35c+i];
    if (value>=ast_hud_icon_counts[14]) Die("Invalid original AST bottle content");
    AstMenuDrawIcon(0x1372+i*0x100,&ast_hud_icons[14][value]);
  }
  unsigned value=g_ram[0xf35b+bottle];
  if (value>countof(ast_menu_bottle_names)) Die("Invalid original AST bottle content");
  AstMenuDrawIcon(0x1360,&ast_hud_icons[14][value]);
  unsigned addr=ast_menu_pos[14];
  AstMenuTile(0x11b2,WORD(g_ram[addr]),false);
  AstMenuTile(0x11b4,WORD(g_ram[addr+2]),false);
  AstMenuTile(0x11f2,WORD(g_ram[addr+0x40]),false);
  AstMenuTile(0x11f4,WORD(g_ram[addr+0x42]),false);
  if (timer_for_flashing_circle&16) {
    static const int16 offsets[]={-64,-62,-2,4,62,68,128,130,-66,-60,132,126};
    static const uint16 tiles[]={0x3c61,0x7c61,0x3c70,0x7c70,0xbc70,0xfc70,0xbc61,0xfc61,0x3c60,0x7c60,0xfc60,0xbc60};
    addr=0x1372+(bottle-1)*0x100;
    for (unsigned i=0;i<countof(offsets);i++) AstMenuTile(addr+offsets[i],tiles[i],false);
    memcpy(g_ram+0x122c,ast_menu_bottle_names[value-1],16);
    memcpy(g_ram+0x126c,ast_menu_bottle_names[value-1]+8,16);
  }
  AstMenuQueueUpload();
}

// Original $8A:C972: draw before applying the vertical input. The selected
// bottle's preview therefore catches up on the following call.
static void AstMenuBottle(void) {
  timer_for_flashing_circle++;
  if (filtered_joypad_L&0x30) {sound_effect_2=17;overworld_map_state=13;return;}
  if (filtered_joypad_H&kJoypadH_Start) {sound_effect_2=18;overworld_map_state=5;}
  else if (filtered_joypad_H&(kJoypadH_Left|kJoypadH_Right)) {
    AstMenuMoveSelection(filtered_joypad_H&kJoypadH_Left?-1:1);
    timer_for_flashing_circle=16;sound_effect_2=32;
    AstMenuDrawItems();AstMenuDrawSelection();
    overworld_map_state++;bottle_menu_expand_row=0;return;
  }
  AstMenuDrawBottleSelection();
  if (filtered_joypad_H&(kJoypadH_Up|kJoypadH_Down)) {
    unsigned old=g_ram[0xf34e], bottle=old;
    int delta=filtered_joypad_H&kJoypadH_Up?-1:1;
    for(unsigned i=0;i<4;i++) {
      bottle=(bottle-1+4+delta)%4+1;
      if(g_ram[0xf35b+bottle]) break;
    }
    if(bottle!=old) {g_ram[0xf34e]=bottle;timer_for_flashing_circle=16;sound_effect_2=32;}
  }
}

// Original $8A:C84D: keep the original rod debug-byte behavior, including
// the extra scroll increment when the debug byte is nonzero.
static void AstMenuClose(void) {
  BG3VOFS_copy2+=8;
  if(BG3VOFS_copy2) return;
  Hud_Rebuild();overworld_map_state=0;submodule_index=0;
  main_module_index=saved_module_for_menu;
  if(current_item_y!=5 && current_item_y!=6) {
    eq_debug_variable=2;link_debug_value_1=0;
  } else if(link_debug_value_1) {
    BG3VOFS_copy2+=8;
  } else eq_debug_variable=0;
}

// Original $8A:D6BC: refresh the episode score and clock before dispatch.
static void AstMenuUpdateFooter(void) {
  if (!overworld_map_state) return;
  unsigned episode=WORD(g_ram[0x2b2]);
  if (episode>6 || (episode&1)) Die("Invalid original AST episode");
  unsigned addr=ast_menu_episode_score[episode>>1];
  unsigned score=WORD(g_ram[addr]) | (unsigned)g_ram[addr+2]<<16;
  // Original decimal conversion has six digit cells and propagates
  // overflow past the first cell into the preceding direct-page word.
  WORD(g_ram[0xff]) += score / 1000000;
  for(int i=5;i>=0;i--) {AstMenuTile(0x1718+i*2,0x2490+score%10,false);score/=10;}
  AstMenuTile(0x1716,0x2490,false);AstMenuTile(0x1724,0x2490,false);
  static const unsigned positions[]={0x170a,0x170c,0x1710,0x1712};
  for(unsigned i=0;i<4;i++) {
    unsigned n=g_ram[0x4cb+i*2];
    if(n>18 || (n&1)) Die("Invalid original AST menu clock digit");
    AstMenuTile(positions[i],ast_hud_clock[n],false);
    AstMenuTile(positions[i]+0x40,ast_hud_clock[n+1],false);
  }
  bool colon=WORD(g_ram[0x19ec])!=0;
  AstMenuTile(0x170e,colon?0x2523:0x207f,false);
  AstMenuTile(0x174e,colon?0xa523:0x207f,false);
}

// Panel geometry is the original menu layout; its changing icons and labels
// come from the configured original tables above. The backup is a separate
// comparison page, not a copy of the active inventory.
static void AstMenuPanelTile(unsigned addr, uint16 tile, bool backup) {
  if (backup) WORD(g_ram[addr+0xb980])=tile;
  else AstMenuTile(addr,tile,false);
}
static void AstMenuBox(unsigned addr, unsigned width, unsigned height, uint16 pal, bool backup) {
  for (unsigned y=0;y<height;y++) for (unsigned x=0;x<width;x++) {
    unsigned tile=0x24f5;
    if (y==0 || y==height-1) tile=(x==0||x==width-1?0xfb:0xf9)|pal|(y?0x8000:0)|(x==width-1?0x4000:0);
    else if(x==0 || x==width-1) tile=0xfc|pal|(x?0x4000:0);
    AstMenuPanelTile(addr+y*0x40+x*2,tile,backup);
  }
}
static void AstMenuPanelIcon(unsigned addr, unsigned table, unsigned item, bool backup) {
  static const unsigned offsets[]={0,2,0x40,0x42};
  unsigned off=table+ast_menu_table_delta-0xe22a+item*8;
  if (off>sizeof(ast_menu_panel_icons)-8) {fprintf(stderr,"table=%x item=%u addr=%x\n",table,item,addr);Die("Invalid original AST panel icon");}
  for(unsigned i=0;i<4;i++) {
    uint16 tile=AstHudRead16(ast_menu_panel_icons+off+i*2);
    if(tile) AstMenuPanelTile(addr+offsets[i],tile,backup);
  }
}
static void AstMenuLabel(unsigned addr, const uint16 *label, bool backup) {
  for(unsigned y=0;y<2;y++)for(unsigned x=0;x<5;x++)AstMenuPanelTile(addr+y*0x40+x*2,label[y*5+x],backup);
}
static unsigned AstMenuEpisode(void) {
  unsigned ep=WORD(g_ram[0x2b2]);
  if(ep>6 || (ep&1)) Die("Invalid original AST menu episode");
  return ep>>1;
}
static void AstMenuDescriptionBox(void) {
  AstMenuBox(0x116a,10,6,0x3c00,false);
  AstMenuBox(0x11aa,10,4,0x2400,true);
  for(unsigned y=0;y<2;y++)for(unsigned x=0;x<8;x++)AstMenuPanelTile(0x11ec+y*0x40+x*2,ast_menu_description[y][x],true);
}
static void AstMenuAbilityPanel(void) {
  AstMenuBox(0x1442,19,9,0x2400,false);AstMenuBox(0x1442,19,9,0x2400,true);
  for(unsigned i=0;i<8;i++)if(g_ram[0xf37b]&(0x80>>i))AstMenuLabel(0x1486+(i/4)*0x82+(i%4)*10,ast_menu_abilities[i],false);
  for(unsigned y=0;y<7;y++)AstMenuTile(0x14a6+y*0x40,0x64fc,false);
  static const unsigned pos[]={0x1484,0x14c4,0x1446,0x1448};
  static const uint16 tile[]={0xa4f0,0x24f2,0x2482,0x2483};
  for(unsigned i=0;i<4;i++)AstMenuTile(pos[i],tile[i],true);
  if(g_ram[0xf354]) {
    if(g_ram[0xf354]>3)Die("Invalid original AST glove");
    AstMenuLabel(0x1486,ast_menu_glove_labels[g_ram[0xf354]-1],false);
  }
  AstMenuPanelIcon(0x15d0,0xe39a-ast_menu_table_delta,g_ram[0xf354],false);
  AstMenuPanelIcon(0x15c8,0xe3ba-ast_menu_table_delta,g_ram[0xf355],false);
  AstMenuPanelIcon(0x15d8,0xe3ca-ast_menu_table_delta,g_ram[0xf356],false);
}
static void AstMenuComparisonItems(void) {
  unsigned ep=AstMenuEpisode();
  for(unsigned i=0;i<26;i++) {
    unsigned value=ast_menu_comparison_items[ep][i];
    if(value)AstMenuPanelIcon(ast_menu_comparison_pos[i],ast_menu_comparison_icon[i],value,true);
  }
}
static void AstMenuProgressPanel(void) {
  unsigned ep=AstMenuEpisode();
  for(unsigned y=0;y<8;y++)for(unsigned x=0;x<10;x++) {
    AstMenuPanelTile(0x12ea+y*0x40+x*2,ast_menu_progress[y][x],false);
    AstMenuPanelTile(0x12ea+y*0x40+x*2,(y==2||y==3||y==5||y==6)?ast_menu_progress_empty[x]:ast_menu_progress[y][x],true);
  }
  for(unsigned i=0;i<8;i++)if(ast_menu_progress_available[ep][i])AstMenuPanelIcon(0x12ea+ast_menu_progress_pos[i],0xe4ba-ast_menu_table_delta,0,true);
  for(unsigned i=0;i<8;i++)if(g_ram[0xf37c]&(1<<i))AstMenuPanelIcon(0x12ea+ast_menu_progress_pos[i],0xe4ba-ast_menu_table_delta,0,false);
}
static void AstMenuEquipmentPanel(void) {
  AstMenuBox(0x156a,10,9,0x2800,false);AstMenuBox(0x156a,10,5,0x2800,true);
  for(unsigned i=0;i<8;i++) {
    AstMenuTile(0x166c+i*2,0x28d7,false);
    AstMenuTile(0x15ac+i*2,ast_menu_equipment_label[0][i],true);
    AstMenuTile(0x16ac+i*2,ast_menu_equipment_label[1][i],false);
  }
  unsigned palace=g_ram[0x40c];
  if(palace==0xff) {
    for(unsigned i=0;i<8;i++)AstMenuTile(0x16ac+i*2,0x24f5,false);
    AstMenuComparisonItems();
    AstMenuPanelIcon(0x16f2,0xe49a-ast_menu_table_delta,g_ram[0xf36d],false);
  }
  AstMenuPanelIcon(0x15ec,0xe3f2-ast_menu_table_delta,g_ram[0xf359]==255?0:g_ram[0xf359],false);
  AstMenuPanelIcon(0x15f2,0xe41a-ast_menu_table_delta,g_ram[0xf35a],false);
  AstMenuPanelIcon(0x15f8,0xe43a-ast_menu_table_delta,g_ram[0xf35b],false);
  if(palace!=0xff) {
    unsigned i=palace>>1;
    unsigned bit=i<16 ? 0x8000>>i : 0;
    if(WORD(g_ram[0xf368])&bit) {
      static const uint16 item[]={0,0xf34b,0xf340,0xf34c,0xf34d,0xf341,0xf346,0xf348,0xf354};
      if(i>=countof(item))Die("Invalid original AST palace item index");
      bool owned=i==8 ? g_ram[0xf354]==2 : i && g_ram[item[i]]!=0;
      AstMenuPanelIcon(0x16f8,0xe462-ast_menu_table_delta,1+owned,false);
    }
    if(WORD(g_ram[0xf36a])&bit)AstMenuPanelIcon(0x16ec,0xe47a-ast_menu_table_delta,1,false);
    if(WORD(g_ram[0xf366])&bit)AstMenuPanelIcon(0x16f2,0xe452-ast_menu_table_delta,1,false);
  }
}
static void AstMenuComparisonPanel(void) {
  unsigned ep=AstMenuEpisode();
  for(unsigned y=0;y<10;y++)for(unsigned x=0;x<17;x++)AstMenuPanelTile(0x1184+y*0x40+x*2,0x24f5,true);
  AstMenuBox(0x169e,16,4,0x2800,true);
  AstMenuPanelTile(0x16e0,0x256a,true);AstMenuPanelTile(0x16e2,0xe42f,true);AstMenuPanelTile(0x16e4,0x257c,true);
  AstMenuComparisonItems();
  for(unsigned y=0;y<2;y++)for(unsigned x=0;x<3;x++)AstMenuLabel(0x1486+y*0x82+x*10,ast_menu_abilities[y*4+x],true);
  if(ast_menu_comparison_glove[ep])AstMenuLabel(0x1486,ast_menu_glove_labels[ast_menu_comparison_glove[ep]-1],true);
}
static void AstMenuFooterLabels(void) {
  static const uint16 label[]={0x248b,0x648b,0x2544,0x2545,0x2546,0x2547,0x248b,0x648b};
  static const uint16 timer[]={0x648b,0x2521,0x2522,0x248b};
  static const uint16 compare[]={0x248b,0x648b,0x24ab,0x24ac,0x248b,0x648b};
  for(unsigned i=0;i<8;i++)AstMenuTile(0x16d6+i*2,label[i],false);
  for(unsigned i=0;i<4;i++)AstMenuTile(0x16ca+i*2,timer[i],false);
  for(unsigned i=0;i<6;i++)AstMenuPanelTile(0x16ca+i*2,compare[i],true);
  unsigned health=ast_menu_comparison_health[AstMenuEpisode()];
  for(unsigned i=0;i<(health+7)/8;i++)AstMenuPanelTile(0x1706+(i/10)*0x40+(i%10)*2,0x24a0,true);
}
static void AstMenuInitialBottlePanel(void) {
  timer_for_flashing_circle=16;
  AstMenuBox(0x12ea,10,19,0x2800,false);
  AstMenuDrawBottleSelection();
}
static void AstMenuInit(void) {
  Hud_SearchForEquippedItem();
  AstMenuDrawItems();AstMenuDescriptionBox();AstMenuAbilityPanel();
  AstMenuProgressPanel();
  AstMenuPanelIcon(0x15e0,0xe3da-ast_menu_table_delta,g_ram[0xf357],false);
  AstMenuEquipmentPanel();AstMenuComparisonPanel();AstMenuFooterLabels();
  if(Hud_HaveAnyItems()) {
    unsigned i=0;while(i<4 && !g_ram[0xf35c+i])i++;
    if(i==4)g_ram[0xf34e]=0;
    else if(!g_ram[0xf34e])g_ram[0xf34e]=i+1;
    if(!g_ram[0xf33f+hud_cur_item])AstMenuMoveSelection(1);
    AstMenuDrawSelection();
    if(hud_cur_item==15)AstMenuInitialBottlePanel();
  }
  timer_for_flashing_circle=16;AstMenuQueueUpload();overworld_map_state++;
}
static void AstMenuRestore(void) {
  AstMenuProgressPanel();
  AstMenuPanelIcon(0x15e0,0xe3da-ast_menu_table_delta,g_ram[0xf357],false);
  AstMenuEquipmentPanel();AstMenuComparisonPanel();
  overworld_map_state=4;AstMenuQueueUpload();
}
