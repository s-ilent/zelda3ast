#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/misc.h"
#include "src/ast_item_receipt.h"
#include "src/hud.h"
#include "src/player.h"
#include "src/dungeon.h"
#include "src/sprite_main.h"

static uint16 InitReceiptFixture(unsigned item, unsigned method, unsigned palace, unsigned scenario) {
  memset(g_ram, 0, 0x20000);
  // Deliberate valid inventory/health/HUD state, varied progress,
  // ammo, bottle content, carry state, palette and auxiliary slots.
  memset(g_ram + 0xc300, scenario * 7, 0x600);
  WORD(g_ram[0x2b2]) = (scenario & 3) * 2;
  cur_palace_index_x2 = palace * 2;
  item_receipt_method = method;
  link_receiveitem_index = item;
  g_ram[0xf340] = 1 + scenario % 4;
  g_ram[0xf341] = scenario ? 1 + scenario % 2 : 0;
  g_ram[0xf347] = scenario % 3;
  g_ram[0xf36e] = 24 + (scenario % 18) * 8;
  g_ram[0xf36f] = g_ram[0xf36e] - (scenario % 3) * 4;
  g_ram[0xf370] = (scenario % 17) * 8;
  g_ram[0xf37c] = scenario * 9;
  g_ram[0xf37d] = scenario % 3;
  g_ram[0xf354] = scenario % 4;
  g_ram[0xf35b] = scenario % 3;
  WORD(g_ram[0xf404]) = scenario * 2183;
  for (unsigned k = 0; k < 4; ++k) g_ram[0xf35c+k] = (scenario + k) % 10;
  g_ram[0xf36d] = scenario % 4;
  g_ram[0xf371] = (scenario * 13) & 255;
  g_ram[0xf377] = (scenario * 11) & 255;
  g_ram[0xf379] = scenario % 100;
  g_ram[0xf37b] = scenario * 11;
  hud_cur_item = scenario & 1 ? 1 : 2;
  g_ram[0x4cb] = scenario % 10 * 2;
  link_state_bits = scenario & 1 ? 0x80 : 0x10;
  link_picking_throw_state = 1;
  link_is_bunny = 1;
  link_cape_mode = (scenario & 4) != 0;
  link_disable_sprite_damage = 1;
  link_x_coord = 0x1200 + scenario * 16;
  BG2HOFS_copy2 = 0x1280;
  link_y_coord = 0x4567;
  ancilla_alloc_rotate = scenario % 5;
  for (unsigned k = 0; k < 5; ++k) ancilla_type[k] = (scenario + k) % 4 == 0 ? 7 : (scenario + k) % 4 == 1 ? 0x2c : 0;
  link_sword_type = scenario % 5;
  link_shield_type = scenario % 4;
  link_auxiliary_state = scenario & 1;
  link_is_running = scenario & 2;
  g_ram[0x32c] = 0x55;
  link_incapacitated_timer = 3;
  static const uint8 exempt_rooms[] = {0x64, 0x74, 0x7d, 0x7f, 0x6e};
  dungeon_room_index = palace ? exempt_rooms[scenario % 5] : 0x54;
  WORD(g_ram[0xf3f5 + (scenario & 3)*3]) = 0xfff0;
  g_ram[0x1ffff] = scenario * 8;
  uint16 chest = 0x1000 + scenario * 0x82;
  scratch_0 = chest;
  // Test ordinary free allocation, an occupied ring with a recycler above
  // the cursor (original scan failure), and the same-type count limit.
  if (scenario == 6) {
    for (unsigned k = 0; k < 5; ++k) ancilla_type[k] = 7;
    ancilla_type[3] = 0x3c; ancilla_alloc_rotate = 1;
  } else if (scenario == 7) {
    for (unsigned k = 0; k < 5; ++k) ancilla_type[k] = 0x22;
  } else if (scenario == 8) {
    for (unsigned k = 0; k < 5; ++k) ancilla_type[k] = 7;
    ancilla_type[1] = 0x0a; ancilla_alloc_rotate = 3;
  } else if (scenario == 9) {
    for (unsigned k = 0; k < 5; ++k) ancilla_type[k] = 7;
  }
  return chest;
}

// Complete original receive-item and chest callers use the production
// campaign score API, without an independently configured score adapter.
int main(int argc, char **argv) {
  assert(argc == 4);
  unsigned week = atoi(argv[3]); assert(week >= 1 && week <= 4);
  size_t rs, as; uint8 *rom = ReadWholeFile(argv[1], &rs), *assets = ReadWholeFile(argv[2], &as);
  assert(rs == 0x100000 && ZeldaInstallAssetPack(assets, as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL); assert(ZeldaConfigureAstCampaign(rom, rs, week));
  uint8 ref_ram[0x20000]; Snes *sn = snes_init(ref_ram); cart_load(sn->cart, 1, rom, rs, 0x4000);
  sn->astReference = true;
  unsigned cases = 0, steps = 0;
  for (unsigned item = 0; item < kAstReceiptItems; ++item) {
    for (unsigned method = 0; method < 4; ++method) {
      for (unsigned palace = 0; palace < 2; ++palace) {
        for (unsigned scenario = 0; scenario < 10; ++scenario) {
          uint16 chest = InitReceiptFixture(item, method, palace, scenario);
          // Synthetic outer RTL return to $87:8000.
          g_ram[0x1fd] = 0xff; g_ram[0x1fe] = 0x7f; g_ram[0x1ff] = 0x87;
          memcpy(ref_ram, g_ram, sizeof ref_ram);
          Cpu *c = sn->cpu; c->k = c->db = 0x87; c->pc = 0x99e8 - (week >= 3 ? 5 : 0); c->dp = 0; c->e = false;
          c->sp = 0x1fc; cpu_setFlags(c, 0x30); c->a = 0; c->x = item * 2; c->y = item;
          unsigned n = 0, minsp = c->sp;
          while (c->k != 0x87 || c->pc != 0x8000) {
            assert(++n < 500000); cpu_runOpcode(c); if (c->sp < minsp) minsp = c->sp;
          }
          assert(c->sp == 0x1ff);
          ZeldaAstReceiveItem(item, chest);
          unsigned diffs = 0;
          for (unsigned a = 16; a < sizeof ref_ram; ++a) {
            if ((a > minsp && a <= 0x1ff) || (a >= 0xc8 && a <= 0xcd)) continue;
            if (g_ram[a] != ref_ram[a]) {
              if (diffs++ < 24) fprintf(stderr, "week=%u item=%02x method=%u palace=%u scenario=%u WRAM %05x native=%02x ref=%02x\n", week,item,method,palace,scenario,a,g_ram[a],ref_ram[a]);
            }
          }
          if (diffs) return 1;
          ++cases; steps += n;
        }
      }
    }
  }
  const uint8 *op = rom + 0xdf8b;
  unsigned bytes = op[1] | op[2] << 8, addr = op[6] | op[7] << 8;
  const uint8 *table = rom + 31*32768 + addr - 0x8000;
  unsigned ordinal[144] = {0}, chests = 0, opened = 0, denied = 0, chest_steps = 0;
  for (unsigned i = 0; i < bytes; i += 3) {
    unsigned raw = table[i] | table[i+1] << 8, room = raw & 0x7fff, item = table[i+2];
    assert(room < 144); unsigned slot = ordinal[room]++; assert(slot < 6);
    for (unsigned key = 0; key < 2; ++key) for (unsigned scenario = 0; scenario < 8; ++scenario) {
      InitReceiptFixture(item, 0, 1, scenario);
      main_module_index = 3; player_is_indoors = 1; dungeon_room_index = room;
      link_auxiliary_state = 0; link_direction_facing = 0;
      bitfield_for_a_button = 0x80;
      index_of_interacting_tile = 0x58 + slot;
      // Source-native key/map/compass flags; synthetic chest position.
      WORD(g_ram[0xf368]) = key ? 0x4000 : 0;
      dung_chest_locations[slot] = 0x284+(scenario&1)*0x80+((scenario>>1)&1)*0x40+((scenario>>2)&1)*0x2000;
      dung_savegame_state_bits = 0x10; dung_door_opened = 0x8000;
      vram_upload_offset = (scenario&1)*24;
      for (unsigned j=0;j<0x2000;j++) {dung_bg2[j]=j*17+scenario; dung_bg2_attr_table[j]=j*29+scenario;}
      // Caller entry is RTS, unlike Link_ReceiveItem's RTL.
      g_ram[0x1fe] = 0xff; g_ram[0x1ff] = 0x7f;
      memcpy(ref_ram, g_ram, sizeof ref_ram);
      Cpu *c = sn->cpu; c->k = c->db = 0x87; c->pc = 0xb565 - (week >= 3 ? 5 : 0);
      c->dp = 0; c->e = false; c->sp = 0x1fd; cpu_setFlags(c, 0x30); c->a = c->x = c->y = 0;
      unsigned n=0,minsp=c->sp;
      while(c->k!=0x87||c->pc!=0x8000) {assert(++n<500000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
      assert(c->sp == 0x1ff);
      ZeldaAstOpenChest();
      bool success = !(raw&0x8000) || key;
      assert(item_receipt_method == success);
      unsigned diffs=0;
      for(unsigned a=16;a<sizeof(ref_ram);a++) {
        if ((a>minsp && a<=0x1ff) || (a>=0xc8 && a<=0xcd)) continue;
        if(g_ram[a]!=ref_ram[a] && diffs++<20) fprintf(stderr,"chest week=%u room=%02x item=%02x key=%u scenario=%u WRAM %05x %02x %02x\n",week,room,item,key,scenario,a,g_ram[a],ref_ram[a]);
      }
      if(diffs)return 1;
      chests++; chest_steps+=n; opened+=success; denied+=!success;
    }
  }
  // The three original preconditions return before any chest operation.
  for (unsigned guard = 0; guard < 3; ++guard) {
    InitReceiptFixture(0, 0, 1, 0);
    link_auxiliary_state = guard == 2; link_direction_facing = guard == 0 ? 2 : 0;
    item_receipt_method = guard == 1; bitfield_for_a_button = 0x80;
    g_ram[0x1fe] = 0xff; g_ram[0x1ff] = 0x7f;
    memcpy(ref_ram, g_ram, sizeof ref_ram);
    Cpu *c = sn->cpu; c->k = c->db = 0x87; c->pc = 0xb565 - (week >= 3 ? 5 : 0);
    c->dp = 0; c->e = false; c->sp = 0x1fd; cpu_setFlags(c, 0x30); c->a = c->x = c->y = 0;
    unsigned n = 0;
    while(c->k!=0x87||c->pc!=0x8000) { assert(++n < 20); cpu_runOpcode(c); }
    assert(c->sp == 0x1ff);
    ZeldaAstOpenChest();
    assert(!memcmp(ref_ram, g_ram, sizeof ref_ram));
  }
  printf("chests=%u opened=%u denied=%u chest_instructions=%u guards=3\n",chests,opened,denied,chest_steps);
  printf("week=%u cases=%u instructions=%u\n", week, cases, steps);
  unsigned heart_sources=0, npc_sources=0, reward_instructions=0;
  for(unsigned source=0;source<2;source++)for(unsigned k=0;k<16;k++)for(unsigned f=0;f<32;f++) {
    InitReceiptFixture(source?0x21:0x26,0,1,f%10);
    sprite_state[k]=9;sprite_type[k]=source?0x1f:0xea;
    sprite_ai_state[k]=2; sprite_A[k]=f&1; sprite_x_hi[k]=(f>>1)&1;
    player_is_indoors=(f>>2)&1; overworld_screen_index=0x20+(f&15);
    cur_palace_index_x2=2;dungeon_room_index=0x54;
    dung_savegame_state_bits=0x10; save_dung_info[0x54]=0x5205;
    g_ram[0xf280+BYTE(overworld_screen_index)]=0x22;
    flag_is_link_immobilized=1;g_ram[0x1fe]=0xff;g_ram[0x1ff]=0x7f;
    memcpy(ref_ram,g_ram,sizeof ref_ram);
    Cpu *c=sn->cpu;c->k=c->db=source?0x86:0x85;c->pc=source?0xaf12:0xecf9;c->dp=0;c->e=false;c->sp=0x1fd;
    cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;
    unsigned n=0,low=c->sp;unsigned bank=c->k;
    while(c->k!=bank||c->pc!=0x8000){assert(++n<500000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;}
    assert(c->sp==0x1ff);
    if(source)Sprite_AstSickKidGrant(k);else Sprite_AstCollectHeartContainer(k);
    unsigned diffs=0;
    for(unsigned a=16;a<sizeof ref_ram;a++)if(!(a>low&&a<=0x1ff)&&!(a>=0xc8&&a<=0xcd)&&g_ram[a]!=ref_ram[a]){
      if(diffs++<20)fprintf(stderr,"WRAM %05x native=%02x ref=%02x\n",a,g_ram[a],ref_ram[a]);
    }
    if(diffs){fprintf(stderr,"week=%u reward source=%u slot=%u fixture=%u diffs=%u\n",week,source,k,f,diffs);return 1;}
    if(source)npc_sources++;else heart_sources++;reward_instructions+=n;
  }
  printf("heart_sources=%u npc_sources=%u reward_instructions=%u\n",heart_sources,npc_sources,reward_instructions);
  snes_free(sn); return 0;
}
