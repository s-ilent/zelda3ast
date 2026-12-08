#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/misc.h"
#include "src/ast_item_receipt.h"
#include "src/hud.h"

// Original post-score effect routine; no score/graphics callback or copied
// reference state. Real HUD, palette, bottle and cape auxiliary operations.
int main(int argc, char **argv) {
  assert(argc == 4);
  unsigned week = atoi(argv[3]); assert(week >= 1 && week <= 4);
  size_t rs, as; uint8 *rom = ReadWholeFile(argv[1], &rs), *assets = ReadWholeFile(argv[2], &as);
  assert(rs == 0x100000 && ZeldaInstallAssetPack(assets, as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL); assert(ZeldaConfigureAstCampaign(rom, rs, week));
  AstReceiptTables tables; assert(AstReceiptTables_Init(&tables, rom, rs));
  uint8 ref_ram[0x20000]; Snes *sn = snes_init(ref_ram); cart_load(sn->cart, 1, rom, rs, 0x4000);
  sn->astReference = true;
  unsigned cases = 0, steps = 0;
  for (unsigned item = 0; item < kAstReceiptItems; ++item) {
    for (unsigned method = 0; method < 4; ++method) {
      for (unsigned palace = 0; palace < ((item == 0x25 || item == 0x32 || item == 0x33) ? 14 : 9); ++palace) {
        for (unsigned scenario = 0; scenario < 32; ++scenario) {
          memset(g_ram, 0, 0x20000);
          // Deliberate valid inventory/health/HUD state, varied progress,
          // ammo, bottle content, carry state, palette and auxiliary slots.
          memset(g_ram + 0xc300, scenario * 7, 0x600);
          WORD(g_ram[0x2b2]) = (scenario & 3) * 2;
          cur_palace_index_x2 = palace * 2;
          item_receipt_method = method;
          link_receiveitem_index = item;
          g_ram[0xf340] = 1 + scenario % 4;
          g_ram[0xf341] = 1 + scenario % 2;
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
          assert(AstReceiptWriteBase(&tables, g_ram, item));
          memcpy(ref_ram, g_ram, sizeof ref_ram);
          Cpu *c = sn->cpu; c->k = c->db = 0x89; c->pc = 0x868a; c->dp = 0; c->e = false;
          c->sp = 0x1ff; cpu_setFlags(c, 0x30); c->a = 0; c->x = item * 2; c->y = item;
          unsigned n = 0, minsp = c->sp;
          while (c->k != 0x89 || c->pc != 0x87a5) {
            assert(++n < 30000); cpu_runOpcode(c); if (c->sp < minsp) minsp = c->sp;
          }
          assert(c->sp == 0x1ff);
          assert(ZeldaAstApplyReceiptEffects(item));
          unsigned diffs = 0;
          for (unsigned a = 16; a < sizeof ref_ram; ++a) {
            if (a > minsp && a <= 0x1ff) continue;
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
  unsigned graphics = 0, gfx_steps = 0;
  for (unsigned item = 0; item < kAstReceiptItems; ++item) {
    for (unsigned scenario = 0; scenario < 20; ++scenario) {
      // Independent receipt graphics entry; all original item indices and
      // every valid sword/shield combination, across the room boundary.
      memset(g_ram, 0, sizeof ref_ram);
      memset(g_ram + 0x9000, scenario * 13, 0x3000);
      memset(g_ram + 0xc300, item + scenario * 7, 0x400);
      memset(g_ram + 0x14000, scenario * 17 + item, 0xc00);
      link_receiveitem_index = item;
      link_sword_type = scenario % 5;
      link_shield_type = scenario / 5;
      dungeon_room_index = scenario & 1 ? 0x60 : 0x5f;
      WORD(g_ram[0x1e74]) = 0xa55a;
      memcpy(ref_ram, g_ram, sizeof ref_ram);
      Cpu *c = sn->cpu; c->k = c->db = 0x89; c->pc = 0x87a5; c->dp = 0; c->e = false;
      c->sp = 0x1ff; cpu_setFlags(c, 0x30); c->a = c->x = c->y = 0;
      unsigned n = 0, minsp = c->sp;
      while (c->k != 0x89 || c->pc != 0x87f2) {
        assert(++n < 500000); cpu_runOpcode(c); if (c->sp < minsp) minsp = c->sp;
      }
      assert(c->sp == 0x1ff);
      assert(ZeldaAstPrepareReceiptGraphics());
      unsigned diffs = 0;
      for (unsigned a = 16; a < sizeof ref_ram; ++a) {
        // Same decompression scratch region as the existing graphics probe.
        if ((a > minsp && a <= 0x1ff) || (a >= 0xc8 && a <= 0xcd)) continue;
        if (g_ram[a] != ref_ram[a]) {
          if (diffs++ < 24) fprintf(stderr, "graphics week=%u item=%02x scenario=%u WRAM %05x native=%02x ref=%02x\n", week,item,scenario,a,g_ram[a],ref_ram[a]);
        }
      }
      if (diffs) return 1;
      ++graphics; gfx_steps += n;
    }
  }
  // Reject actual unsupported indices/pointers before any mutation.
  assert(AstReceiptWriteBase(&tables, g_ram, 0x37));
  WORD(g_ram[0x2b2]) = 8;
  memcpy(ref_ram, g_ram, sizeof ref_ram);
  assert(!ZeldaAstApplyReceiptEffects(0x37) && !memcmp(g_ram, ref_ram, sizeof ref_ram));
  WORD(g_ram[0x2b2]) = 0;
  cur_palace_index_x2 = 18;
  memcpy(ref_ram, g_ram, sizeof ref_ram);
  assert(!ZeldaAstApplyReceiptEffects(0x37) && !memcmp(g_ram, ref_ram, sizeof ref_ram));
  assert(AstReceiptWriteBase(&tables, g_ram, 0x32));
  cur_palace_index_x2 = 28;
  memcpy(ref_ram, g_ram, sizeof ref_ram);
  assert(!ZeldaAstApplyReceiptEffects(0x32) && !memcmp(g_ram, ref_ram, sizeof ref_ram));
  g_ram[2] = 0x7f;
  memcpy(ref_ram, g_ram, sizeof ref_ram);
  assert(!ZeldaAstApplyReceiptEffects(0x32) && !memcmp(g_ram, ref_ram, sizeof ref_ram));
  link_receiveitem_index = kAstReceiptItems;
  memcpy(ref_ram, g_ram, sizeof ref_ram);
  assert(!ZeldaAstPrepareReceiptGraphics() && !memcmp(g_ram, ref_ram, sizeof ref_ram));
  printf("week=%u cases=%u instructions=%u graphics=%u graphics_instructions=%u\n", week, cases, steps, graphics, gfx_steps);
  snes_free(sn); return 0;
}
