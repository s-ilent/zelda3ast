// Linux test-only SDL interposer. Never seed or modify native game state.
#define _GNU_SOURCE
#include <SDL.h>
#include <dlfcn.h>
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdatomic.h>
#include "src/types.h"
#include "src/variables.h"
#include "src/zelda_rtl.h"
#ifdef NDEBUG
#error Desktop route checks require assertions
#endif
extern int SDL_RenderReadPixels(SDL_Renderer *, const SDL_Rect *, Uint32, void *, int);
static unsigned frames, scheduled = ~0u, visible, changes, events;
static uint64_t last_hash, sequence = 14695981039346656037ull;
static uint16_t x, y, held;
static bool controller, done, started, outside, returned;
static SDL_Joystick *virtual_pad;
static unsigned outdoor_frames, outdoor_moves, return_frames, indoor_moves;
static unsigned waypoint, destination_frames, destination_moves, crossed_at;
static unsigned last_module = ~0u, last_sub = ~0u;
static _Atomic unsigned callbacks, sample_values, nonzero_values, peak;
static unsigned outdoor_callbacks, returned_callbacks, crossing_callbacks;

// Replay only the external timing input used by the executable's modeled
// H-counter source. SDL's own clocks, delays, device callbacks and event
// queue remain real. The SDL host still performs the original RNG arithmetic.
Uint64 SDL_GetPerformanceCounter(void) {
  static Uint64 (*real)(void);
  if (!real) real = dlsym(RTLD_NEXT, "SDL_GetPerformanceCounter");
  assert(real);
  if (getenv("REPLAY_HCOUNTER")) {
    Dl_info caller, game;
    if (dladdr(__builtin_return_address(0), &caller) && dladdr(&g_zenv, &game) &&
        caller.dli_fbase == game.dli_fbase) {
      static unsigned clock_frame = ~0u, ordinal;
      if (clock_frame != frames) { clock_frame = frames; ordinal = 0; }
      Uint64 frequency = SDL_GetPerformanceFrequency();
      assert(++ordinal < 10000);
      return frames * frequency / 60 + ordinal * frequency / 1000000;
    }
  }
  return real();
}

static void Key(unsigned bit, bool down) {
  static const SDL_Keycode keys[12] = {[4]=SDLK_UP,[5]=SDLK_DOWN,[6]=SDLK_LEFT,[7]=SDLK_RIGHT,[8]=SDLK_x};
  static const unsigned buttons[12] = {[4]=SDL_CONTROLLER_BUTTON_DPAD_UP,[5]=SDL_CONTROLLER_BUTTON_DPAD_DOWN,[6]=SDL_CONTROLLER_BUTTON_DPAD_LEFT,[7]=SDL_CONTROLLER_BUTTON_DPAD_RIGHT,[8]=SDL_CONTROLLER_BUTTON_B};
  SDL_Event e = {0};
  if (controller) {
    assert(virtual_pad && !SDL_JoystickSetVirtualButton(virtual_pad, buttons[bit], down));
    ++events;
    return;
  } else {
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.keysym.sym = keys[bit]; e.key.state = down;
  }
  assert(SDL_PushEvent(&e) == 1);
  events++;
}

int SDL_PollEvent(SDL_Event *e) {
  static int (*real)(SDL_Event *);
  if (!real) real = dlsym(RTLD_NEXT, "SDL_PollEvent");
  assert(real);
  if (scheduled != frames && !done) {
    scheduled = frames;
    controller = getenv("CONTROLLER") != NULL;
    if (controller && !virtual_pad) {
      // A connected SDL device has an instance ID and a real host-owned handle.
      // Let SDL produce the events instead of impersonating an unknown ID.
      int i = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, 15, 0);
      assert(i >= 0 && SDL_IsGameController(i));
      virtual_pad = SDL_JoystickOpen(i);
      assert(virtual_pad);
    }
    bool roundtrip = getenv("ROUNDTRIP") != NULL;
    bool crossing = getenv("CROSSING") != NULL;
    unsigned w = g_ram[0x1fff9], module = ZeldaGetMainModule();
    assert(w >= 1 && w <= 4 && !g_zenv.ast_reference_seeded);
    assert(!crossing || (w == 4 && !roundtrip));
    static const unsigned final[] = {0xaa,0x83,0xf4,0};
    bool control = module == 7 && !submodule_index && !link_player_handler_state &&
        !flag_is_link_immobilized && !player_sleep_in_bed_state && !link_pose_for_item && !messaging_module &&
        (w == 4 ? (g_ram[0xf404] & 0x80) && g_ram[0xf3ce] == 1 : dialogue_message_index == final[w-1]);
    if (control) started = true;
    if (started && w == 4) assert(g_ram[0xf3ce] == 1);
    if (module != last_module || submodule_index != last_sub || frames % 30 == 0) {
      fprintf(stderr, "ROUTE %u %02x/%02x/%02x room=%04x screen=%04x xy=%04x,%04x start=%u follow=%u\n",
          frames,module,submodule_index,subsubmodule_index,dungeon_room_index,overworld_screen_index,link_x_coord,link_y_coord,started,g_ram[0xf3ce]);
      last_module = module; last_sub = submodule_index;
    }
    if (module == 9 && !submodule_index && !player_is_indoors) {
      if (!outside) outdoor_callbacks = atomic_load(&callbacks);
      if (!outside && crossing) assert(overworld_screen_index == 0x13);
      outside = true; outdoor_frames++;
      if (outdoor_frames > 1 && (x != link_x_coord || y != link_y_coord)) outdoor_moves++;
      if (crossing && overworld_screen_index == 0x14) {
        if (!destination_frames) { crossed_at = frames; crossing_callbacks = atomic_load(&callbacks); }
        destination_frames++;
        if (destination_frames > 1 && (x != link_x_coord || y != link_y_coord)) destination_moves++;
      }
    }
    if (outside && module == 7 && !submodule_index && player_is_indoors) {
      if (!returned) returned_callbacks = atomic_load(&callbacks);
      returned = true; return_frames++;
      if (return_frames > 1 && (x != link_x_coord || y != link_y_coord)) indoor_moves++;
    }
    if ((!roundtrip && !crossing && outdoor_frames >= 81) || (roundtrip && return_frames >= 33) ||
        (crossing && destination_frames >= 33) || frames >= 3000) {
      static const uint16_t rooms[] = {0x61,0x4e,0x60,0x0e};
      static const uint16_t screens[] = {0x1e,0x18,0x2c,0x13};
      assert(frames < 3000 && started && outside && outdoor_moves >= 10);
      assert(dungeon_room_index == rooms[w-1]);
      if (crossing) assert(!player_is_indoors && !returned && overworld_screen_index == 0x14 &&
                           destination_frames == 33 && destination_moves >= 20 && crossed_at);
      else if (roundtrip) assert(returned && player_is_indoors && indoor_moves >= 20);
      else assert(!player_is_indoors && overworld_screen_index == screens[w-1]);
      assert(visible > 100 && changes > 20 && events > 20);
      if (getenv("ROUTE_AUDIO")) {
        assert(outdoor_callbacks > 100);
        assert(atomic_load(&callbacks) > outdoor_callbacks);
        if (roundtrip) assert(returned_callbacks > outdoor_callbacks && atomic_load(&callbacks) > returned_callbacks);
        if (crossing) assert(crossing_callbacks > outdoor_callbacks && atomic_load(&callbacks) > crossing_callbacks);
      }
      printf("ROUTE_END episode=%u frames=%u outdoor=%u visible=%u events=%u outdoor_moves=%u return=%u indoor_moves=%u room=%04x screen=%04x final=%016llx sequence=%016llx follow=%u\n",
          w,frames,outdoor_frames,visible,events,outdoor_moves,return_frames,indoor_moves,dungeon_room_index,overworld_screen_index,(unsigned long long)last_hash,(unsigned long long)sequence,g_ram[0xf3ce]);
      if (crossing) printf("CROSSING completed_at=%u destination_frames=%u destination_moves=%u crossing_callbacks=%u\n",
                           crossed_at,destination_frames,destination_moves,crossing_callbacks);
      fflush(stdout);
      if (virtual_pad) SDL_JoystickClose(virtual_pad);
      SDL_Event quit = {.type=SDL_QUIT}; assert(SDL_PushEvent(&quit) == 1); done = true;
    } else {
      static const uint16_t target[] = {0x278,0x1d78,0x178,0x1cf8};
      uint16_t in = 0;
      // Dialogue dismissal and navigation are ordinary SDL input, not state changes.
      if (module == 14 && frames % (w == 4 ? 8 : 2) == 0) in = 0x100;
      else if (started && module == 7 && !submodule_index && !outside)
        in = link_x_coord > target[w-1]+1 ? 0x40 : link_x_coord+1 < target[w-1] ? 0x80 : 0x20;
      else if (crossing && outside && module == 9 && !submodule_index) {
        // Navigation waypoints are test data, not production entry conditions.
        static const uint16_t path[][2] = {{1880,1258},{1888,1258},{1888,1370},{2024,1370},{2048,1370}};
        if (destination_frames) in = 0x80;
        else {
          while (waypoint < sizeof(path)/sizeof(*path) && abs((int)link_x_coord-path[waypoint][0])<=1 &&
                 abs((int)link_y_coord-path[waypoint][1])<=1) waypoint++;
          if (waypoint < sizeof(path)/sizeof(*path)) {
            int dx=(int)path[waypoint][0]-link_x_coord,dy=(int)path[waypoint][1]-link_y_coord;
            in=abs(dx)>1 ? (dx<0 ? 0x40 : 0x80) : (dy<0 ? 0x10 : 0x20);
          }
        }
      } else if (outside && module == 9 && !submodule_index)
        in = roundtrip ? (outdoor_frames <= 12 ? 0x20 : 0x10) :
            outdoor_frames <= 20 ? 0x20 : outdoor_frames <= 40 ? 0x80 : outdoor_frames <= 60 ? 0x10 : 0x40;
      else if (returned && module == 7 && !submodule_index) in = return_frames <= 16 ? 0x10 : 0x20;
      for (unsigned b = 4; b <= 8; b++) if ((in ^ held) & (1u << b)) Key(b, !!(in & (1u << b)));
      held = in; x = link_x_coord; y = link_y_coord;
    }
  }
  return real(e);
}

void SDL_RenderPresent(SDL_Renderer *r) {
  static void (*real)(SDL_Renderer *);
  if (!real) real = dlsym(RTLD_NEXT, "SDL_RenderPresent");
  assert(real);
  static uint32_t pix[256*224]; SDL_Rect rect = {0,0,256,224};
  assert(SDL_RenderReadPixels(r,&rect,SDL_PIXELFORMAT_ARGB8888,pix,256*4) == 0);
  uint64_t h = 14695981039346656037ull; bool nonzero = false;
  for (unsigned i = 0; i < 256*224; i++) {
    uint32_t c = pix[i] & 0xffffff;
    nonzero |= c != 0; h = (h ^ c) * 1099511628211ull;
  }
  visible += nonzero; changes += frames && h != last_hash;
  last_hash = h; sequence = (sequence ^ h) * 1099511628211ull; frames++;
  real(r);
}

// The real device calls this observer, which invokes the original callback unchanged.
static void (*game_callback)(void *, Uint8 *, int);
static void *game_userdata;
static void CaptureAudio(void *unused, Uint8 *stream, int len) {
  (void)unused; game_callback(game_userdata, stream, len);
  const int16_t *pcm = (const int16_t *)stream;
  unsigned nonzero = 0, max = 0;
  for (int i = 0; i < len / 2; i++) {
    int v = pcm[i]; unsigned a = v < 0 ? -v : v;
    nonzero += a != 0; if (a > max) max = a;
  }
  atomic_fetch_add(&callbacks, 1); atomic_fetch_add(&sample_values, len / 2);
  atomic_fetch_add(&nonzero_values, nonzero);
  unsigned prev = atomic_load(&peak);
  while (max > prev && !atomic_compare_exchange_weak(&peak, &prev, max)) {}
}
SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device, int capture,
    const SDL_AudioSpec *desired, SDL_AudioSpec *obtained, int changes) {
  SDL_AudioDeviceID (*real)(const char *,int,const SDL_AudioSpec *,SDL_AudioSpec *,int) = dlsym(RTLD_NEXT,"SDL_OpenAudioDevice");
  assert(real && !capture && desired->callback && desired->format == AUDIO_S16);
  SDL_AudioSpec spec = *desired;
  game_callback = spec.callback; game_userdata = spec.userdata; spec.callback = CaptureAudio;
  return real(device,capture,&spec,obtained,changes);
}
void SDL_CloseAudioDevice(SDL_AudioDeviceID id) {
  void (*real)(SDL_AudioDeviceID) = dlsym(RTLD_NEXT,"SDL_CloseAudioDevice");
  assert(real); real(id);
  printf("SDL_AUDIO callbacks=%u samples=%u nonzero=%u peak=%u outdoor_callbacks=%u returned_callbacks=%u\n",
      atomic_load(&callbacks),atomic_load(&sample_values),atomic_load(&nonzero_values),atomic_load(&peak),outdoor_callbacks,returned_callbacks);
  fflush(stdout);
  assert(atomic_load(&callbacks) > 100 && atomic_load(&nonzero_values) > 1000 && atomic_load(&peak) > 0);
}
