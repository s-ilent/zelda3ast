#define _GNU_SOURCE
#include <SDL.h>
#include <assert.h>
#include <dlfcn.h>
#include <inttypes.h>
#include <stdatomic.h>
#include "src/assets.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "src/ast_boot.h"
#include "src/ast_save.h"
#include "src/zelda_rtl.h"
#include "src/sprite.h"
#include "src/variables.h"

static unsigned presents, scheduled=~0u, events, logical, held;
static bool done, controller;
static SDL_Joystick *pad;
static FILE *trace;
static unsigned samples, visible, changes, entry_callbacks;
static uint64_t last_hash, sequence;
static _Atomic unsigned callbacks, pcm_values, nonzero_values;

static uint8 Counter(void *unused) { (void)unused; return 0xff; }
static void Key(unsigned bit, bool down) {
  static const SDL_Keycode keys[12]={[4]=SDLK_UP,[5]=SDLK_DOWN,[6]=SDLK_LEFT,[7]=SDLK_RIGHT,[8]=SDLK_x};
  static const unsigned buttons[12]={[4]=SDL_CONTROLLER_BUTTON_DPAD_UP,[5]=SDL_CONTROLLER_BUTTON_DPAD_DOWN,[6]=SDL_CONTROLLER_BUTTON_DPAD_LEFT,[7]=SDL_CONTROLLER_BUTTON_DPAD_RIGHT,[8]=SDL_CONTROLLER_BUTTON_B};
  if (controller) assert(SDL_JoystickSetVirtualButton(pad, buttons[bit], down)==0);
  else { SDL_Event e={0}; e.type=down?SDL_KEYDOWN:SDL_KEYUP;e.key.keysym.sym=keys[bit];e.key.state=down;assert(SDL_PushEvent(&e)==1); }
  ++events;
}
int SDL_PollEvent(SDL_Event *e) {
  static int (*real)(SDL_Event*); if(!real)real=dlsym(RTLD_NEXT,"SDL_PollEvent");assert(real);
  if(!trace&&!done){trace=fopen(getenv("AST_TRACE"),"r");assert(trace);controller=getenv("CONTROLLER")!=NULL;
    // Explicitly model the same external counter input as the independently
    // recorded headless host trace. No gameplay state or assets are seeded.
    Sprite_SetAstCounterSource(Counter,NULL);
    if(controller){int i=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,6,15,0);assert(i>=0&&SDL_IsGameController(i));pad=SDL_JoystickOpen(i);assert(pad);}
  }
  if(scheduled!=presents&&!done&&ZeldaAstBootGetPhase()==kAstBootNeedsLandingNmi){
    scheduled=presents;
    assert(!g_zenv.ast_reference_seeded);
    char line[512]; unsigned f,in,m,sub,room,screen,x,y,sword,key,health,minute,ticks;
    assert(fgets(line,sizeof(line),trace) && !strncmp(line,"T ",2));
    assert(sscanf(line,"T %u %x %x %x %x %x %x %x %x %x %x %x %x",&f,&in,&m,&sub,&room,&screen,&x,&y,&sword,&key,&health,&minute,&ticks)==13);
    if(f!=logical||m!=ZeldaGetMainModule()||sub!=submodule_index||room!=dungeon_room_index||screen!=overworld_screen_index||x!=link_x_coord||y!=link_y_coord||sword!=link_sword_type||key!=g_ram[0xf371]||health!=g_ram[0xf36f]||minute!=g_ram[0x1ffff]||ticks!=WORD(g_ram[0x1fffa])) {
      fprintf(stderr,"DIVERGENCE expected %s actual T %u %04x %02x %02x %04x %04x %04x %04x %02x %02x %02x %02x %04x\n",line,logical,in,ZeldaGetMainModule(),submodule_index,dungeon_room_index,overworld_screen_index,link_x_coord,link_y_coord,link_sword_type,g_ram[0xf371],g_ram[0xf36f],g_ram[0x1ffff],WORD(g_ram[0x1fffa]));abort();
    }
    ++logical;
    if (m==7 && !sub && room==0x54 && !entry_callbacks) entry_callbacks=atomic_load(&callbacks);

    long pos=ftell(trace);assert(pos>=0); bool final=false;
    if(fgets(line,sizeof(line),trace)&&!strncmp(line,"NATURAL_SWORD ",14))final=true;
    else assert(!fseek(trace,pos,SEEK_SET));
    if(final){assert(fgetc(trace)==EOF);
      for(unsigned i=0;i<kNumberOfAssets;i++)assert(!g_asset_ptrs[i]);
      assert(samples>100 && visible>100 && changes>20);
      assert(link_sword_type==1&&room==0x44&&m==7&&!submodule_index&&!flag_is_link_immobilized);assert(AstSaveValidate(g_zenv.sram,g_zenv.sram_size)==kAstSaveOk);
      printf("COLD_SDL PASS logical=%u presents=%u events=%u mode=%s sword=%u health=%u room=%04x samples=%u visible=%u changes=%u sequence=%016" PRIx64 "\n",
             f,presents,events,controller?"controller":"keyboard",sword,health,room,samples,visible,changes,sequence);
      fputs(line,stdout);fflush(stdout);
      fclose(trace);trace=NULL;done=true;if(pad)SDL_JoystickClose(pad); SDL_Event q={.type=SDL_QUIT};assert(SDL_PushEvent(&q)==1);
    }else {assert(!(in&~0x1f0)); for(unsigned bit=4;bit<=8;bit++)if((held^in)&(1u<<bit))Key(bit,!!(in&(1u<<bit)));held=in;}
  }
  return real(e);
}
void SDL_RenderPresent(SDL_Renderer *r) {
  static void(*real)(SDL_Renderer*);if(!real)real=dlsym(RTLD_NEXT,"SDL_RenderPresent");assert(real);
  // Sample actual output rather than treating a presentation call as visible.
  if (!(presents % 30)) {
    static uint32_t pix[256*224]; SDL_Rect rect={0,0,256,224};
    assert(SDL_RenderReadPixels(r,&rect,SDL_PIXELFORMAT_ARGB8888,pix,256*4)==0);
    uint64_t hash=14695981039346656037ull; bool nonzero=false;
    for(unsigned i=0;i<256*224;i++) {uint32_t c=pix[i]&0xffffff;nonzero|=c!=0;hash=(hash^c)*1099511628211ull;}
    visible+=nonzero;changes+=samples && last_hash!=hash;last_hash=hash;sequence=(sequence^hash)*1099511628211ull;++samples;
  }
  ++presents;real(r);
}

// Observe real SDL callbacks without substituting any PCM or changing timing.
static void (*game_callback)(void *,Uint8 *,int);
static void *game_userdata;
static void CaptureAudio(void *unused,Uint8 *stream,int len) {
  (void)unused;game_callback(game_userdata,stream,len);
  const int16_t *pcm=(const int16_t *)stream;unsigned nonzero=0;
  for(int i=0;i<len/2;i++)nonzero+=pcm[i]!=0;
  atomic_fetch_add(&callbacks,1);atomic_fetch_add(&pcm_values,len/2);atomic_fetch_add(&nonzero_values,nonzero);
}
SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device,int capture,const SDL_AudioSpec *desired,SDL_AudioSpec *obtained,int changes) {
  SDL_AudioDeviceID (*real)(const char *,int,const SDL_AudioSpec *,SDL_AudioSpec *,int)=dlsym(RTLD_NEXT,"SDL_OpenAudioDevice");
  assert(real&&!capture&&desired->callback&&desired->format==AUDIO_S16);
  SDL_AudioSpec spec=*desired;game_callback=spec.callback;game_userdata=spec.userdata;spec.callback=CaptureAudio;
  return real(device,capture,&spec,obtained,changes);
}
void SDL_CloseAudioDevice(SDL_AudioDeviceID id) {
  void (*real)(SDL_AudioDeviceID)=dlsym(RTLD_NEXT,"SDL_CloseAudioDevice");assert(real);real(id);
  printf("COLD_AUDIO callbacks=%u samples=%u nonzero=%u entry_callbacks=%u\n",atomic_load(&callbacks),atomic_load(&pcm_values),atomic_load(&nonzero_values),entry_callbacks);
  assert(entry_callbacks>100&&atomic_load(&callbacks)>entry_callbacks&&atomic_load(&nonzero_values)>1000);
}
