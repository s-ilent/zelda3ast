#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"

// Synthetic indoor tile/weapon fixtures, not a complete gameplay frame.
int main(int argc, char **argv) {
  assert(argc == 4);
  unsigned week = atoi(argv[3]); assert(week <= 4);
  size_t rs, as;
  uint8 *rom = ReadWholeFile(argv[1], &rs), *assets = ReadWholeFile(argv[2], &as);
  assert(rs == 0x100000 && ZeldaInstallAssetPack(assets, as));
  if (week) {
    ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
    assert(ZeldaConfigureAstCampaign(rom, rs, week));
  } else { ZeldaInitialize(); ZeldaSetLanguage(NULL); }
  uint8 ref_ram[0x20000]; Snes *sn = snes_init(ref_ram);
  cart_load(sn->cart, 1, rom, rs, 0x4000);
  unsigned delta = week >= 3 ? 5 : 0;
  unsigned entry = week ? 0x9ea7 - delta : 0x9c66;
  unsigned cases = 0, beams = 0, instructions = 0;
  static const uint8 swords[] = {0, 1, 2, 3, 4, 255};
  for (unsigned s = 0; s < sizeof(swords); s++)
    for (unsigned saved = 0; saved < (week ? 5 : 1); saved++)
      for (unsigned health = 0; health < 4; health++)
        for (unsigned event = 0; event < (week ? 4 : 1); event++)
          for (unsigned direction = 0; direction < 4; direction++)
            for (unsigned occupied = 0; occupied < 3; occupied++) {
              memset(g_ram, 0, sizeof(ref_ram));
              link_sword_type = swords[s];
              g_ram[0xf422] = saved;
              g_ram[week ? 0xf36e : 0xf36c] = 24;
              g_ram[week ? 0xf36f : 0xf36d] = (uint8[]){0,20,21,24}[health];
              if (week) { g_ram[0xf36c] = 0x55; g_ram[0xf36d] = 0x66; }
              g_ram[0x2b2] = event & 1 ? 4 : 2;
              g_ram[0x1e00] = event & 2 ? 1 : 0;
              main_module_index = week ? 3 : 7;
              player_is_indoors = 1;
              link_x_coord = link_y_coord = 0x80;
              link_direction_facing = direction * 2;
              link_direction = 0x8f; button_b_frames = 7;
              link_spin_attack_step_counter = 3;
              link_delay_timer_spin_attack = 12;
              if (occupied == 1) ancilla_type[2] = 0x31;
              if (occupied == 2) memset(ancilla_type, 1, 5);
              memcpy(ref_ram, g_ram, sizeof(ref_ram));
              Cpu *c = sn->cpu;
              c->k = c->db = 0x87; c->pc = entry; c->dp = 0; c->e = false;
              cpu_setFlags(c, 0x30); c->a = c->x = c->y = 0;
              c->sp = 0x1fd; ref_ram[0x1fe] = 0xff; ref_ram[0x1ff] = 0x7f;
              unsigned minsp = c->sp, steps = 0;
              while (c->k != 0x87 || c->pc != 0x8000 || c->sp != 0x1ff) {
                assert(++steps < 10000); cpu_runOpcode(c); if (c->sp < minsp) minsp = c->sp;
              }
              HandleSwordSfxAndBeam();
              assert(c->mf && c->xf && c->db == 0x87);
              unsigned diffs = 0;
              for (unsigned a = 0; a < sizeof(ref_ram); a++) {
                // CPU-only tile collision temporaries R0/R2/R4/R14 and scratch_b.
                if (a > minsp && a <= 0x1ff) continue;
                if (a == 0 || a == 2 || a == 4 || a == 14 || a == 0x72) continue;
                if (g_ram[a] != ref_ram[a]) {
                  if (diffs++ < 25) fprintf(stderr, "WRAM %05x native=%02x ref=%02x\n", a,g_ram[a],ref_ram[a]);
                }
              }
              if (diffs) { fprintf(stderr,"week=%u sword=%u saved=%u health=%u event=%u dir=%u occupied=%u diffs=%u\n",week,swords[s],saved,health,event,direction,occupied,diffs);return 1; }
              for (unsigned a=0;a<5;a++) if (ancilla_type[a]==0xc || ancilla_type[a]==4) beams++;
              cases++; instructions+=steps;
            }
  printf("week=%u cases=%u beams=%u reference_instructions=%u\n", week,cases,beams,instructions);
  unsigned swings = 0, frames = 0;
  for (unsigned direction = 0; direction < 4; direction++)
    for (unsigned sword = 1; sword <= 4; sword++) {
      memset(g_ram, 0, sizeof(ref_ram));
      link_sword_type = sword;
      g_ram[week ? 0xf36e : 0xf36c] = 24;
      g_ram[week ? 0xf36f : 0xf36d] = 24;
      main_module_index = week ? 3 : 7;
      player_is_indoors = 1;
      link_x_coord = link_y_coord = 0x80;
      tilemap_location_calc_mask = 0x1ff;
      link_direction_facing = direction * 2;
      memcpy(ref_ram, g_ram, sizeof(ref_ram));
      Cpu *c = sn->cpu;
      unsigned minsp = 0x1fd;
      for (unsigned f = 0; f < 24; f++) {
        // Apply a B press, hold for two calls, release for the remainder.
        joypad1H_last = ref_ram[0xf0] = f < 3 ? kJoypadH_B : 0;
        filtered_joypad_H = ref_ram[0xf4] = f == 0 ? kJoypadH_B : 0;
        c->k = c->db = 0x87; c->pc = week ? 0x9f29 - delta : 0x9cd9;
        c->dp = 0; c->e = false; cpu_setFlags(c, 0x30); c->a = c->x = c->y = 0;
        c->sp = 0x1fd; ref_ram[0x1fe] = 0xff; ref_ram[0x1ff] = 0x7f;
        unsigned steps = 0;
        while (c->k != 0x87 || c->pc != 0x8000 || c->sp != 0x1ff) {
          assert(++steps < 10000); cpu_runOpcode(c); if (c->sp < minsp) minsp = c->sp;
        }
        Link_CheckForSwordSwing();
        unsigned diffs = 0;
        for (unsigned a = 0; a < sizeof(ref_ram); a++) {
          if (a > minsp && a <= 0x1ff) continue;
          // R10 is additionally used by the step-five tile detection call.
          if (a == 0 || a == 2 || a == 4 || a == 10 || a == 14 || a == 0x72) continue;
          if (g_ram[a] != ref_ram[a]) {
            if (diffs++ < 25) fprintf(stderr,"swing WRAM %05x native=%02x ref=%02x\n",a,g_ram[a],ref_ram[a]);
          }
        }
        if (diffs) { fprintf(stderr,"week=%u sword=%u dir=%u frame=%u step=%u diffs=%u\n",week,sword,direction,f,button_b_frames,diffs); return 1; }
        frames++;
      }
      assert(!button_b_frames && !(button_mask_b_y & 0x80));
      swings++;
    }
  printf("week=%u swings=%u input_calls=%u\n", week, swings, frames);
  snes_free(sn); return 0;
}
