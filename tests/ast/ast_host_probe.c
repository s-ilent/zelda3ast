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
  int status = AstHostRun(argc - 1, argv + 1);
  if (status) assert(!g_zenv.ram); // all tested invalid inputs fail before init
  return status;
}
