#define _GNU_SOURCE
#include <SDL.h>
#include <dlfcn.h>
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include "src/zelda_rtl.h"
static unsigned frames;
static bool quit;
int SDL_PollEvent(SDL_Event *e) {
  static int (*real)(SDL_Event *); if (!real) real=dlsym(RTLD_NEXT,"SDL_PollEvent");
  if (!quit && frames >= 32) {
    assert(!g_zenv.ast_reference_seeded && g_zenv.sram_size==0x4000);
    const char *path=getenv("AST_TEST_SRAM"); assert(path);
    FILE *f=fopen(path,"wb"); assert(f && fwrite(g_zenv.sram,1,g_zenv.sram_size,f)==g_zenv.sram_size && !fclose(f));
    SDL_Event q={.type=SDL_QUIT}; assert(SDL_PushEvent(&q)==1); quit=true;
  }
  return real(e);
}
void SDL_RenderPresent(SDL_Renderer *r) {
  static void (*real)(SDL_Renderer *); if (!real) real=dlsym(RTLD_NEXT,"SDL_RenderPresent");
  ++frames; real(r);
}
