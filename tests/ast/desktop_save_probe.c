#define _GNU_SOURCE
#include <SDL.h>
#include <dlfcn.h>
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdatomic.h>
#include "src/zelda_rtl.h"
#include "src/variables.h"
static _Atomic unsigned frames;
static unsigned scheduled = ~0u, outdoor_frames, outdoor_moves, indoor_frames, indoor_moves;
static bool quit, outside;
static uint16_t held, x, y;
static unsigned pause_state, pause_frame, paused_minute, paused_countdown;
static Uint32 pause_at, resumed_at, first_present;
static unsigned resume_span;

static void TogglePause(void) {
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = SDLK_p;
  e.key.keysym.mod = KMOD_SHIFT;
  e.key.state = SDL_PRESSED;
  assert(SDL_PushEvent(&e) == 1);
  e.type = SDL_KEYUP; e.key.state = 0;
  assert(SDL_PushEvent(&e) == 1);
}

// Pause via ordinary SDL key events, not a host or game-state write.
static void PauseRoute(bool ast) {
  if (!pause_state && (ast ? outdoor_frames == 4 : frames == 40)) {
    pause_state = 1; pause_frame = frames; pause_at = SDL_GetTicks();
    if (ast) {
      paused_minute = g_ram[0x1ffff]; paused_countdown = WORD(g_ram[0x1fffa]);
    }
    TogglePause();
  } else if (pause_state == 1) {
    assert(frames == pause_frame);
    if (ast) assert(g_ram[0x1ffff] == paused_minute &&
                    WORD(g_ram[0x1fffa]) == paused_countdown);
    if (SDL_GetTicks() - pause_at >= 350) {
      pause_state = 2; resumed_at = SDL_GetTicks(); TogglePause();
    }
  }
}

// Virtual controllers are real SDL devices, not arbitrary event IDs. SDL
// generates axis/button and removal events when their state changes.
static SDL_Joystick *pads[2];
static SDL_JoystickID pad_ids[2], detached_id = -1;
static unsigned detach_checks;

static void AttachPad(unsigned n) {
  int i = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, 15, 0);
  assert(i >= 0 && SDL_IsGameController(i));
  pads[n] = SDL_JoystickOpen(i);
  assert(pads[n]);
  pad_ids[n] = SDL_JoystickInstanceID(pads[n]);
  assert(pad_ids[n] >= 0);
}

static void DetachPad(unsigned n) {
  assert(pads[n]);
  for (int i = 0; i < SDL_NumJoysticks(); ++i) {
    if (SDL_JoystickGetDeviceInstanceID(i) != pad_ids[n]) continue;
    assert(!SDL_JoystickDetachVirtual(i));
    detached_id = pad_ids[n];
    SDL_JoystickClose(pads[n]);
    pads[n] = NULL;
    return;
  }
  assert(0 && "virtual controller missing");
}

static void PadButton(unsigned n, unsigned button, bool down) {
  assert(pads[n] && !SDL_JoystickSetVirtualButton(pads[n], button, down));
}

static void PadAxis(unsigned n, unsigned axis, int value) {
  assert(pads[n] && !SDL_JoystickSetVirtualAxis(pads[n], axis, value));
}

static void Key(unsigned bit, bool down) {
  static const SDL_Keycode keys[12] = {[4]=SDLK_UP,[5]=SDLK_DOWN,[6]=SDLK_LEFT,[7]=SDLK_RIGHT,[8]=SDLK_x};
  static const unsigned buttons[12] = {[4]=SDL_CONTROLLER_BUTTON_DPAD_UP,[5]=SDL_CONTROLLER_BUTTON_DPAD_DOWN,[6]=SDL_CONTROLLER_BUTTON_DPAD_LEFT,[7]=SDL_CONTROLLER_BUTTON_DPAD_RIGHT,[8]=SDL_CONTROLLER_BUTTON_B};
  SDL_Event e = {0};
  if (getenv("CONTROLLER")) {
    PadButton(0, buttons[bit], down);
    return;
  } else {
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.keysym.sym = keys[bit]; e.key.state = down;
  }
  assert(SDL_PushEvent(&e) == 1);
}

// Exercise the shared host's actual SDL events after an ordinary room exit.
// Inspect the NMI's last sampled controller byte, never write game state.
static unsigned input_step, input_errors;
static void InputKey(SDL_Keycode key, bool down, unsigned mod) {
  SDL_Event e = {0};
  e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
  e.key.keysym.sym = key; e.key.keysym.mod = mod; e.key.state = down;
  assert(SDL_PushEvent(&e) == 1);
}
static void InputPad(bool down) {
  PadButton(0, SDL_CONTROLLER_BUTTON_DPAD_DOWN, down);
}
static void InputAxis(int value) {
  PadAxis(0, SDL_CONTROLLER_AXIS_LEFTX, value);
}
static bool InputRoute(void) {
  static const uint8_t expected[] = {
    1, 0, 4, 4, 0, 1, 4, 1, 0, 1, 0, 0,
    1, 1, 1, 1, 1, 0, 1, 0, 4, 4, 0, 1, 0, 0,
  };
  if (input_step) {
    if (detached_id >= 0) {
      // The host must close its controller reference after the removal event.
      if (SDL_GameControllerFromInstanceID(detached_id)) {
        fprintf(stderr, "INPUT detached controller %d still open\n", detached_id);
        ++input_errors;
      }
      detached_id = -1;
      ++detach_checks;
    }
    unsigned actual = joypad1H_last2;
    unsigned want = expected[input_step - 1];
    if (actual != want) {
      fprintf(stderr, "INPUT step=%u expected=%02x actual=%02x\n", input_step, want, actual);
      ++input_errors;
    }
    if (input_step == sizeof(expected)) {
      printf("INPUT_ROUTE checks=%u errors=%u detached=%u\n", input_step, input_errors, detach_checks);
      assert(detach_checks == 3);
      fflush(stdout);
      assert(!input_errors);
      return true;
    }
  }
  switch (input_step++) {
    case 0:
      for (unsigned b = 4; b <= 8; ++b) if (held & (1u << b)) Key(b, false);
      held = 0;
      InputKey(SDLK_RIGHT, true, KMOD_NONE); break;
    case 1: InputKey(SDLK_RIGHT, false, KMOD_SHIFT); break;
    case 2: InputKey(SDLK_RIGHT, false, KMOD_NONE);
      InputKey(SDLK_DOWN, true, KMOD_NONE); InputPad(true); break;
    case 3: InputKey(SDLK_DOWN, false, KMOD_NONE); break;
    case 4: InputPad(false); break;
    case 5: InputAxis(32767); break;
    case 6: InputKey(SDLK_DOWN, true, KMOD_NONE); break;
    case 7: InputKey(SDLK_DOWN, false, KMOD_NONE); break;
    case 8: InputAxis(0); break;
    case 9: InputKey(SDLK_RIGHT, true, KMOD_NONE); break;
    case 10: {
      SDL_Event e = {0}; e.type = SDL_WINDOWEVENT; e.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
      assert(SDL_PushEvent(&e) == 1); break;
    }
    case 11: InputKey(SDLK_RIGHT, false, KMOD_NONE); break;
    case 12: PadButton(0, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, true); break;
    case 13: PadButton(1, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, true); break;
    case 14: PadButton(0, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, false); break;
    case 15: PadButton(0, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, true); break;
    case 16: DetachPad(0); break;
    case 17: PadButton(1, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, false); break;
    case 18: PadAxis(1, SDL_CONTROLLER_AXIS_LEFTX, 32767); break;
    case 19: DetachPad(1); break;
    case 20: AttachPad(0); InputKey(SDLK_DOWN, true, KMOD_NONE); break;
    case 21: PadButton(0, SDL_CONTROLLER_BUTTON_DPAD_DOWN, true); break;
    case 22: PadButton(0, SDL_CONTROLLER_BUTTON_DPAD_DOWN, false);
      InputKey(SDLK_DOWN, false, KMOD_NONE); break;
    case 23: PadAxis(0, SDL_CONTROLLER_AXIS_LEFTX, 32767); break;
    case 24: DetachPad(0); break;
    case 25: break;
  }
  return false;
}

// Observe ordinary native gameplay on both fresh and loaded saves. Do not
// assume the fresh opening dialogue occurs when reloading an existing save.
static bool PlayRoute(void) {
  unsigned week = g_ram[0x1fff9], module = ZeldaGetMainModule();
  assert(week >= 1 && week <= 4 && frames < 3000 && !g_zenv.ast_reference_seeded);
  static const uint16_t rooms[] = {0x61,0x4e,0x60,0x0e};
  static const uint16_t screens[] = {0x1e,0x18,0x2c,0x13};
  static const uint16_t target[] = {0x278,0x1d78,0x178,0x1cf8};
  bool control = module == 7 && !submodule_index && !link_player_handler_state &&
      !flag_is_link_immobilized && !player_sleep_in_bed_state && !link_pose_for_item && !messaging_module;
  uint16_t input = 0;
  if (getenv("AST_TEST_INPUT") && (input_step || (module == 9 && !submodule_index && !player_is_indoors)))
    return InputRoute();
  if (module == 9 && !submodule_index && !player_is_indoors) {
    assert(overworld_screen_index == screens[week-1]);
    outside = true;
    if (++outdoor_frames > 1 && (x != link_x_coord || y != link_y_coord)) outdoor_moves++;
    input = outdoor_frames <= 12 ? 0x20 : 0x10;
  } else if (outside && module == 7 && !submodule_index && player_is_indoors) {
    assert(dungeon_room_index == rooms[week-1]);
    if (++indoor_frames > 1 && (x != link_x_coord || y != link_y_coord)) indoor_moves++;
    input = indoor_frames <= 16 ? 0x10 : 0x20;
  } else if (module == 14 && frames % (week == 4 ? 8 : 2) == 0) input = 0x100;
  else if (!outside && control)
    input = link_x_coord > target[week-1]+1 ? 0x40 : link_x_coord+1 < target[week-1] ? 0x80 : 0x20;
  if (indoor_frames == 33) {
    assert(outdoor_moves >= 10 && indoor_moves >= 20);
    printf("SAVE_ROUTE episode=%u frames=%u outdoor_moves=%u indoor_moves=%u\n",week,frames,outdoor_moves,indoor_moves);
    return true;
  }
  for (unsigned b = 4; b <= 8; b++) if ((held ^ input) & (1u << b)) Key(b, !!(input & (1u << b)));
  held = input; x = link_x_coord; y = link_y_coord;
  return false;
}

// Let the native broadcast run to its terminal commit after normal input.
// Unlike the short save route, this observer never requests SDL_QUIT.
static void EpisodeRoute(void) {
  unsigned week = WORD(g_ram[0x2b2]) / 2 + 1, module = ZeldaGetMainModule();
  static const uint16_t target[] = {0x278, 0x1d78, 0x178, 0x1cf8};
  assert(week >= 1 && week <= 4 && frames < 240000 && !g_zenv.ast_reference_seeded);
  assert(!ZeldaAstEpisodeCompleted()); // host must not poll a subsequent frame
  bool control = module == 7 && !submodule_index && !link_player_handler_state &&
      !flag_is_link_immobilized && !player_sleep_in_bed_state && !link_pose_for_item && !messaging_module;
  if (module == 9 && !submodule_index && !player_is_indoors) {
    if (!outside) printf("EPISODE_OUTSIDE frames=%u\n", (unsigned)frames);
    outside = true;
  }
  uint16_t input = 0;
  if (module == 14 && frames % (week == 4 ? 8 : 2) == 0) input = 0x100;
  else if (!outside && control)
    input = link_x_coord > target[week-1]+1 ? 0x40 : link_x_coord+1 < target[week-1] ? 0x80 : 0x20;
  if (!outside) assert(frames < 3000);
  for (unsigned b = 4; b <= 8; b++) if ((held ^ input) & (1u << b)) Key(b, !!(input & (1u << b)));
  held = input;
}

void SDL_Quit(void) {
  void (*real)(void) = dlsym(RTLD_NEXT, "SDL_Quit");
  assert(real);
  if (getenv("AST_TEST_EPISODE")) {
    assert(outside && ZeldaAstEpisodeCompleted() && !g_zenv.ast_reference_seeded);
    const char *path = getenv("AST_TEST_SRAM"); assert(path);
    FILE *f = fopen(path, "wb");
    assert(f && g_zenv.sram_size == 0x4000 && fwrite(g_zenv.sram,1,g_zenv.sram_size,f)==g_zenv.sram_size && !fclose(f));
    printf("EPISODE_TERMINAL frames=%u\n", (unsigned)frames);
    fflush(stdout);
  }
  real();
}

int SDL_PollEvent(SDL_Event *e) {
  static int (*real)(SDL_Event *); if (!real) real=dlsym(RTLD_NEXT,"SDL_PollEvent");
  if (!quit && getenv("AST_TEST_PAUSE")) PauseRoute(true);
  if (!quit && getenv("ALTTP_TEST_PAUSE")) PauseRoute(false);
  if (!quit && scheduled != frames) {
    if (!frames) {
      if (getenv("CONTROLLER") || getenv("AST_TEST_INPUT") || getenv("ALTTP_TEST_INPUT")) AttachPad(0);
      if (getenv("AST_TEST_INPUT") || getenv("ALTTP_TEST_INPUT")) AttachPad(1);
    }
    scheduled = frames;
    bool alttp_input = getenv("ALTTP_TEST_INPUT") != NULL;
    if (getenv("AST_TEST_EPISODE")) { EpisodeRoute(); return real(e); }
    bool finish = alttp_input ? (frames >= 300 && InputRoute()) :
        getenv("AST_TEST_ROUTE") ? PlayRoute() : frames >= 32;
    if (finish) {
      if (getenv("AST_TEST_PAUSE") || getenv("ALTTP_TEST_PAUSE")) {
        assert(pause_state == 3);
        printf("PAUSE_ROUTE paused_ms=%u first_to_ninth_ms=%u\n", resumed_at - pause_at, resume_span);
        fflush(stdout);
        // Eight 60 Hz frame intervals should take ~133 ms, not a catch-up burst.
        assert(resume_span >= 100);
      }
      if (alttp_input) {
        SDL_Event q = {.type = SDL_QUIT}; assert(SDL_PushEvent(&q) == 1); quit = true;
        return real(e);
      }
      assert(!g_zenv.ast_reference_seeded && g_zenv.sram_size==0x4000);
      if (getenv("AST_TEST_REPLAY_SAVE") && getenv("AST_TEST_ROUTE")) {
        assert(g_ram[0x1ffff] == 7 && g_ram[0x1fff0] == 0x21);
        assert(WORD(g_ram[0x1fff7]) == 0x2345);
        printf("REPLAY_SAVE minute=%u marker=%u\n", g_ram[0x1ffff], g_ram[0x1fff0]);
      }
      const char *path=getenv("AST_TEST_SRAM"); assert(path);
      FILE *f=fopen(path,"wb"); assert(f && fwrite(g_zenv.sram,1,g_zenv.sram_size,f)==g_zenv.sram_size && !fclose(f));
      const char *remove = getenv("AST_TEST_REMOVE_OUTPUT"), *replace = getenv("AST_TEST_REPLACE_OUTPUT");
      if (remove) assert(!unlink(remove));
      if (replace) {
        // The fourth bank is outside the native checksum. Modify it on disk
        // without changing native state or making the cartridge invalid.
        f = fopen(replace,"r+b"); assert(f && !fseek(f,0x3fff,SEEK_SET));
        int byte = fgetc(f); assert(byte != EOF && !fseek(f,0x3fff,SEEK_SET));
        assert(fputc(byte ^ 1,f) != EOF && !fclose(f));
      }
      SDL_Event q={.type=SDL_QUIT}; assert(SDL_PushEvent(&q)==1); quit=true;
    }
  }
  return real(e);
}
void SDL_RenderPresent(SDL_Renderer *r) {
  static void (*real)(SDL_Renderer *); if (!real) real=dlsym(RTLD_NEXT,"SDL_RenderPresent");
  if (getenv("AST_TEST_EPISODE")) assert(!ZeldaAstEpisodeCompleted());
  ++frames; real(r);
  if (pause_state == 2) {
    if (frames == pause_frame + 1) first_present = SDL_GetTicks();
    if (frames == pause_frame + 9) {
      resume_span = SDL_GetTicks() - first_present;
      pause_state = 3;
    }
  }
}

// Forward the real device callback and observe, rather than synthesize, PCM.
// The first 32 presented frames include the original pre-landing sound $06.
static void (*game_callback)(void *, Uint8 *, int);
static void *game_userdata;
static _Atomic unsigned startup_nonzero, pcm_nonzero, callbacks, programme_pairs, programme_plus_spc;
static void ObserveAudio(void *unused, Uint8 *stream, int len) {
  (void)unused;
  if (!atomic_load(&callbacks) && getenv("AST_TEST_LATE_AUDIO")) SDL_Delay(200);
  game_callback(game_userdata, stream, len);
  const int16_t *pcm = (const int16_t *)stream;
  unsigned nonzero = 0;
  for (int i = 0; i < len / 2; i++) nonzero += pcm[i] != 0;
  if (getenv("AST_TEST_PROGRAMME")) {
    for (int i = 0; i + 1 < len / 2; i += 2) {
      int left = pcm[i] - 14000, right = pcm[i+1] + 12000;
      if (!left && !right) atomic_fetch_add(&programme_pairs, 1);
      else if (abs(left) < 5000 && abs(right) < 5000) atomic_fetch_add(&programme_plus_spc, 1);
    }
  }
  atomic_fetch_add(&callbacks, 1);
  atomic_fetch_add(&pcm_nonzero, nonzero);
  if (atomic_load(&frames) < 32) atomic_fetch_add(&startup_nonzero, nonzero);
}

SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device, int capture,
    const SDL_AudioSpec *desired, SDL_AudioSpec *obtained, int changes) {
  SDL_AudioDeviceID (*real)(const char *, int, const SDL_AudioSpec *, SDL_AudioSpec *, int) = dlsym(RTLD_NEXT, "SDL_OpenAudioDevice");
  assert(real);
  if (!getenv("AST_TEST_STARTUP_AUDIO")) return real(device, capture, desired, obtained, changes);
  assert(!capture && desired->callback && desired->format == AUDIO_S16);
  SDL_AudioSpec spec = *desired;
  game_callback = spec.callback; game_userdata = spec.userdata;
  spec.callback = ObserveAudio;
  return real(device, capture, &spec, obtained, changes);
}

// Exercise the real host's frame deadline reset when an audio device
// transition takes longer than the remaining frame budget. The SDL event
// queue, game state, callback and wall-clock remain real.
void SDL_PauseAudioDevice(SDL_AudioDeviceID id, int pause_on) {
  void (*real)(SDL_AudioDeviceID, int) = dlsym(RTLD_NEXT, "SDL_PauseAudioDevice");
  assert(real);
  if (!pause_on && pause_state == 2 && getenv("AST_TEST_RESUME_STALL")) {
    SDL_Delay(180);
    printf("RESUME_STALL injected_ms=180\n");
    fflush(stdout);
  }
  real(id, pause_on);
}

void SDL_CloseAudioDevice(SDL_AudioDeviceID id) {
  void (*real)(SDL_AudioDeviceID) = dlsym(RTLD_NEXT, "SDL_CloseAudioDevice");
  assert(real); real(id);
  if (getenv("AST_TEST_STARTUP_AUDIO")) {
    printf("STARTUP_AUDIO callbacks=%u startup_nonzero=%u total_nonzero=%u\n",
        atomic_load(&callbacks), atomic_load(&startup_nonzero), atomic_load(&pcm_nonzero));
    fflush(stdout);
    assert(atomic_load(&callbacks) && atomic_load(&startup_nonzero) > 100);
    if (getenv("AST_TEST_PROGRAMME")) {
      printf("PROGRAMME_AUDIO pairs=%u plus_spc=%u\n", atomic_load(&programme_pairs), atomic_load(&programme_plus_spc));
      assert(atomic_load(&programme_pairs) > 10000 && atomic_load(&programme_plus_spc) > 100);
    }
  }
}
