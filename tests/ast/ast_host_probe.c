// Same entry as main.c, without the unavailable SDL development headers.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/ast_host.h"
int main(int argc, char **argv) {
  // The legacy paths must not be intercepted by the AST option gate.
  char *legacy[] = {"--config", "settings.ini", "zelda3.sfc"};
  assert(!AstHostRequested(0, NULL));
  assert(!AstHostRequested(3, legacy));
  assert(!AstHostRequested(1, legacy + 2));
  if (!AstHostRequested(argc - 1, argv + 1)) return 3;
  bool preview = false;
  int status = AstHostPrepare(argc - 1, argv + 1, &preview);
  if (status) { assert(!g_zenv.ram); return status; } // tested invalid inputs fail before init
  if (!preview) return 0;
  // Same adapter as main.c, but no SDL/rendering. Controller-only fixture;
  // original frame comparison remains in original_offline_full_boot_probe.c.
  unsigned w = g_ram[0x1fff9], free_frames = 0, moves = 0;
  assert(w >= 1 && w <= 4);
  static const unsigned final[] = {0xaa, 0x83, 0xf4, 0};
  for (unsigned frame = 0; frame < 2400; frame++) {
    bool message = main_module_index == 0x0a;
    bool control = main_module_index == 3 && !submodule_index && !link_player_handler_state &&
        !flag_is_link_immobilized && !player_sleep_in_bed_state && !link_pose_for_item && !messaging_module &&
        (w == 4 ? (g_ram[0xf404] & 0x80) && g_ram[0xf3ce] == 1 : dialogue_message_index == final[w-1]);
    if (control && ++free_frames == (w == 4 ? 33 : 23)) break;
    uint16 input = message && frame % (w == 4 ? 8 : 2) == 0 ? 0x0100 : control ?
        (w == 1 ? 0x0040 : w == 2 ? 0x0020 : w == 3 ? 0x0080 :
         link_x_coord > 0x1cf9 ? 0x0040 : link_x_coord < 0x1cf7 ? 0x0080 : 0x0020) : 0;
    uint16 x = link_x_coord, y = link_y_coord;
    assert(AstHostAdvanceOpeningFrame(input));
    assert(!g_zenv.ast_reference_seeded);
    if (control && (x != link_x_coord || y != link_y_coord)) moves++;
  }
  assert(free_frames == (w == 4 ? 33 : 23) && moves == (w == 3 ? 6 : w == 4 ? 32 : 22));
  printf("AST opening adapter: episode %u, %u movement frames.\n", w, moves);
  return 0;
}
