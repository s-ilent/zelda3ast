#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <SDL.h>
#ifdef _WIN32
#include "platform/win32/volume_control.h"
#include <direct.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#include "snes/ppu.h"

#include "types.h"
#include "variables.h"

#include "zelda_rtl.h"
#include "zelda_cpu_infra.h"

#include "config.h"
#include "assets.h"
#include "load_gfx.h"
#include "util.h"
#include "audio.h"
#include "ast_soundlink.h"
#include "ast_host.h"
#include "ast_boot.h"
#include "sprite.h"

static bool g_run_without_emu = 0;
static bool g_ast_preview;

// The original RNG samples a latched PPU H counter. The offline native
// host has no cycle-level PPU clock; model that external input using SDL's
// monotonic counter. Original differential probes supply their own source.
static uint64 g_ast_counter_epoch, g_ast_counter_frequency;
static uint8 AstDesktopCounterSample(void *context) {
  (void)context;
  return AstHostHorizontalCounter(SDL_GetPerformanceCounter() - g_ast_counter_epoch,
                                  g_ast_counter_frequency);
}

// Forwards
static bool LoadRom(const char *filename);
static void LoadLinkGraphics();
static void RenderNumber(uint8 *dst, size_t pitch, int n, bool big);
static void HandleInput(int keyCode, int modCode, bool pressed);
static void RebuildDigitalInputs(void);
static void HandleCommand(uint32 j, bool pressed);
static int RemapSdlButton(int button);
static void HandleGamepadInput(SDL_JoystickID id, int button, bool pressed);
static void CloseOneGamepad(SDL_JoystickID id);
static bool CommandHeld(unsigned cmd);
static void HandleGamepadAxisInput(int gamepad_id, int axis, int value);
static void OpenOneGamepad(int i);
static void HandleVolumeAdjustment(int volume_adjustment);
static void LoadAssets();
static void SwitchDirectory();

enum {
  kDefaultFullscreen = 0,
  kMaxWindowScale = 10,
  kDefaultFreq = 44100,
  kDefaultChannels = 2,
  kDefaultSamples = 2048,
};

static const char kWindowTitle[] = "The Legend of Zelda: A Link to the Past";
static uint32 g_win_flags = SDL_WINDOW_RESIZABLE;
static SDL_Window *g_window;

static uint8 g_paused, g_turbo, g_replay_turbo = true, g_cursor = true;
static uint8 g_current_window_scale;
static uint8 g_gamepad_buttons;
static int g_input1_state;
static bool g_display_perf;
static int g_curr_fps;
static int g_ppu_render_flags = 0;
static int g_snes_width, g_snes_height;
static int g_sdl_audio_mixer_volume = SDL_MIX_MAXVOLUME;
static struct RendererFuncs g_renderer_funcs;
// SDL instance IDs, not device indices, identify connected controllers.
// Each physical controller owns its held buttons and press-time bindings.
typedef struct Gamepad {
  struct Gamepad *next;
  SDL_GameController *controller;
  SDL_JoystickID id;
  uint32 held;
  uint16 commands[kGamepadBtn_Count];
  int x, y;
} Gamepad;
static Gamepad *g_gamepads, *g_analog_gamepad;
// Same keycode domain as FindCmdForSdlKey, without modifier bits. Keep the
// press-time binding until release, including when the modifiers change.
static uint16 g_keyboard_cmds[1024];

void NORETURN Die(const char *error) {
#if defined(NDEBUG) && defined(_WIN32)
  SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, kWindowTitle, error, NULL);
#endif
  fprintf(stderr, "Error: %s\n", error);
  exit(1);
}

void ChangeWindowScale(int scale_step) {
  if ((SDL_GetWindowFlags(g_window) & (SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MINIMIZED | SDL_WINDOW_MAXIMIZED)) != 0)
    return;
  int screen = SDL_GetWindowDisplayIndex(g_window);
  if (screen < 0) screen = 0;
  int max_scale = kMaxWindowScale;
  SDL_Rect bounds;
  int bt = -1, bl, bb, br;
  // note this takes into effect Windows display scaling, i.e., resolution is divided by scale factor
  if (SDL_GetDisplayUsableBounds(screen, &bounds) == 0) {
    // this call may take a while before it is reported by Windows (or not at all in my testing)
    if (SDL_GetWindowBordersSize(g_window, &bt, &bl, &bb, &br) != 0) {
      // guess based on Windows 10/11 defaults
      bl = br = bb = 1;
      bt = 31;
    }
    // Allow a scale level slightly above the max that fits on screen
    int mw = (bounds.w - bl - br + g_snes_width / 4) / g_snes_width;
    int mh = (bounds.h - bt - bb + g_snes_height / 4) / g_snes_height;
    max_scale = IntMin(mw, mh);
  }
  int new_scale = IntMax(IntMin(g_current_window_scale + scale_step, max_scale), 1);
  g_current_window_scale = new_scale;
  int w = new_scale * g_snes_width;
  int h = new_scale * g_snes_height;

  //SDL_RenderSetLogicalSize(g_renderer, w, h);
  SDL_SetWindowSize(g_window, w, h);
  if (bt >= 0) {
    // Center the window on top of the mouse
    int mx, my;
    SDL_GetGlobalMouseState(&mx, &my);
    int wx = IntMax(IntMin(mx - w / 2, bounds.x + bounds.w - bl - br - w), bounds.x + bl);
    int wy = IntMax(IntMin(my - h / 2, bounds.y + bounds.h - bt - bb - h), bounds.y + bt);
    SDL_SetWindowPosition(g_window, wx, wy);
  } else {
    SDL_SetWindowPosition(g_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
  }
}

#define RESIZE_BORDER 20
static SDL_HitTestResult HitTestCallback(SDL_Window *win, const SDL_Point *pt, void *data) {
  uint32 flags = SDL_GetWindowFlags(win);
  if ((flags & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0 || (flags & SDL_WINDOW_FULLSCREEN) != 0)
    return SDL_HITTEST_NORMAL;

  if ((SDL_GetModState() & KMOD_CTRL) != 0)
    return SDL_HITTEST_DRAGGABLE;

  int w, h;
  SDL_GetWindowSize(win, &w, &h);

  if (pt->y < RESIZE_BORDER) {
    return (pt->x < RESIZE_BORDER) ? SDL_HITTEST_RESIZE_TOPLEFT :
           (pt->x >= w - RESIZE_BORDER) ? SDL_HITTEST_RESIZE_TOPRIGHT : SDL_HITTEST_RESIZE_TOP;
  } else if (pt->y >= h - RESIZE_BORDER) {
    return (pt->x < RESIZE_BORDER) ? SDL_HITTEST_RESIZE_BOTTOMLEFT :
           (pt->x >= w - RESIZE_BORDER) ? SDL_HITTEST_RESIZE_BOTTOMRIGHT : SDL_HITTEST_RESIZE_BOTTOM;
  } else {
    if (pt->x < RESIZE_BORDER) {
      return SDL_HITTEST_RESIZE_LEFT;
    } else if (pt->x >= w - RESIZE_BORDER) {
      return SDL_HITTEST_RESIZE_RIGHT;
    }
  }
  return SDL_HITTEST_NORMAL;
}

static void DrawPpuFrameWithPerf() {
  int render_scale = PpuGetCurrentRenderScale(g_zenv.ppu, g_ppu_render_flags);
  uint8 *pixel_buffer = 0;
  int pitch = 0;

  g_renderer_funcs.BeginDraw(g_snes_width * render_scale,
                             g_snes_height * render_scale,
                             &pixel_buffer, &pitch);
  if (g_display_perf || g_config.display_perf_title) {
    static float history[64], average;
    static int history_pos;
    uint64 before = SDL_GetPerformanceCounter();
    ZeldaDrawPpuFrame(pixel_buffer, pitch, g_ppu_render_flags);
    uint64 after = SDL_GetPerformanceCounter();
    float v = (double)SDL_GetPerformanceFrequency() / (after - before);
    average += v - history[history_pos];
    history[history_pos] = v;
    history_pos = (history_pos + 1) & 63;
    g_curr_fps = average * (1.0f / 64);
  } else {
    ZeldaDrawPpuFrame(pixel_buffer, pitch, g_ppu_render_flags);
  }
  if (g_display_perf)
    RenderNumber(pixel_buffer + pitch * render_scale, pitch, g_curr_fps, render_scale == 4);
  g_renderer_funcs.EndDraw();
}

static SDL_mutex *g_audio_mutex;
static uint8 *g_audiobuffer, *g_audiobuffer_cur, *g_audiobuffer_end;
// Keep native SPC intact until samples are submitted to SDL. The radio
// latch can change between callbacks that consume portions of one block.
static uint8 *g_programmebuffer;
static int g_frames_per_block;
static uint8 g_audio_channels;
static AstSoundLink g_ast_programme;

static void SDLCALL AudioCallback(void *userdata, Uint8 *stream, int len) {
  if (SDL_LockMutex(g_audio_mutex)) Die("Mutex lock failed!");
  while (len != 0) {
    if (g_audiobuffer_end - g_audiobuffer_cur == 0) {
      ZeldaRenderAudio((int16*)g_audiobuffer, g_frames_per_block, g_audio_channels);
      if (g_ast_programme.file) {
        memcpy(g_programmebuffer, g_audiobuffer, g_frames_per_block * g_audio_channels * sizeof(int16));
        // Advance the programme timeline even when the radio output is muted.
        AstSoundLinkMix(&g_ast_programme, (int16*)g_programmebuffer, g_frames_per_block, g_audio_channels);
      }
      g_audiobuffer_cur = g_audiobuffer;
      g_audiobuffer_end = g_audiobuffer + g_frames_per_block * g_audio_channels * sizeof(int16);
    }
    int n = IntMin(len, g_audiobuffer_end - g_audiobuffer_cur);
    const uint8 *source = g_audiobuffer_cur;
    if (g_ast_programme.file && !ZeldaAstProgrammeMuted())
      source = g_programmebuffer + (g_audiobuffer_cur - g_audiobuffer);
    if (g_sdl_audio_mixer_volume == SDL_MIX_MAXVOLUME) {
      memcpy(stream, source, n);
    } else {
      SDL_memset(stream, 0, n);
      SDL_MixAudioFormat(stream, source, AUDIO_S16, n, g_sdl_audio_mixer_volume);
    }
    g_audiobuffer_cur += n;
    stream += n;
    len -= n;
  }

  ZeldaDiscardUnusedAudioFrames();
  SDL_UnlockMutex(g_audio_mutex);
}

// State for sdl renderer
static SDL_Renderer *g_renderer;
static SDL_Texture *g_texture;
static SDL_Rect g_sdl_renderer_rect;

static bool SdlRenderer_Init(SDL_Window *window) {

  if (g_config.shader)
    fprintf(stderr, "Warning: Shaders are supported only with the OpenGL backend\n");

  SDL_Renderer *renderer = SDL_CreateRenderer(g_window, -1,
                                              g_config.output_method == kOutputMethod_SDLSoftware ? SDL_RENDERER_SOFTWARE :
                                              SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (renderer == NULL) {
    printf("Failed to create renderer: %s\n", SDL_GetError());
    return false;
  }
  SDL_RendererInfo renderer_info;
  SDL_GetRendererInfo(renderer, &renderer_info);
  if (kDebugFlag) {
    printf("Supported texture formats:");
    for (int i = 0; i < renderer_info.num_texture_formats; i++)
      printf(" %s", SDL_GetPixelFormatName(renderer_info.texture_formats[i]));
    printf("\n");
  }
  g_renderer = renderer;
  if (!g_config.ignore_aspect_ratio)
    SDL_RenderSetLogicalSize(renderer, g_snes_width, g_snes_height);
  if (g_config.linear_filtering)
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "best");

  int tex_mult = (g_ppu_render_flags & kPpuRenderFlags_4x4Mode7) ? 4 : 1;
  g_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                g_snes_width * tex_mult, g_snes_height * tex_mult);
  if (g_texture == NULL) {
    printf("Failed to create texture: %s\n", SDL_GetError());
    return false;
  }
  return true;
}

static void SdlRenderer_Destroy() {
  SDL_DestroyTexture(g_texture);
  SDL_DestroyRenderer(g_renderer);
}

static void SdlRenderer_BeginDraw(int width, int height, uint8 **pixels, int *pitch) {
  g_sdl_renderer_rect.w = width;
  g_sdl_renderer_rect.h = height;
  if (SDL_LockTexture(g_texture, &g_sdl_renderer_rect, (void **)pixels, pitch) != 0) {
    printf("Failed to lock texture: %s\n", SDL_GetError());
    return;
  }
}

static void SdlRenderer_EndDraw() {

//  uint64 before = SDL_GetPerformanceCounter();
  SDL_UnlockTexture(g_texture);
//  uint64 after = SDL_GetPerformanceCounter();
//  float v = (double)(after - before) / SDL_GetPerformanceFrequency();
//  printf("%f ms\n", v * 1000);
  SDL_RenderClear(g_renderer);
  SDL_RenderCopy(g_renderer, g_texture, &g_sdl_renderer_rect, NULL);
  SDL_RenderPresent(g_renderer); // vsyncs to 60 FPS?
}

static const struct RendererFuncs kSdlRendererFuncs  = {
  &SdlRenderer_Init,
  &SdlRenderer_Destroy,
  &SdlRenderer_BeginDraw,
  &SdlRenderer_EndDraw,
};

void OpenGLRenderer_Create(struct RendererFuncs *funcs, bool use_opengl_es);

#undef main
int main(int argc, char** argv) {
  argc--, argv++;
  // The existing leading --config option belongs to the shared host.
  // Resolve it before dispatching campaign-specific arguments.
  const char *config_file = NULL;
  if (argc >= 2 && strcmp(argv[0], "--config") == 0) {
    config_file = argv[1];
    argc -= 2, argv += 2;
  }
  if (AstHostRequested(argc, argv)) {
    // Explicit AST input, before config/chdir and the default ALTTP path.
    // Use the shared audio lock for startup and the desktop frame loop.
    g_audio_mutex = SDL_CreateMutex();
    if (!g_audio_mutex) Die("No mutex");
    int status = AstHostPrepareDesktop(argc, argv, &g_ast_preview);
    if (status || !g_ast_preview) {
      SDL_DestroyMutex(g_audio_mutex);
      return status;
    }
    argc = 0; // Never interpret an AST argument as an ALTTP ROM.
  }
  if (!g_ast_preview && !config_file)
    SwitchDirectory();
  ParseConfigFile(config_file);
  const AstHostProgramme *programme = g_ast_preview ? AstHostGetProgramme() : NULL;
  if (programme && !g_config.enable_audio) {
    fprintf(stderr, "AST broadcast audio requires EnableAudio=1.\n");
    return 1;
  }
  if (g_ast_preview) {
    // Preserve original game inputs and ordinary SNES geometry. Only host
    // display/input settings apply; no ALTTP assets, MSU, language or saves.
    // A live audio device consumes one queued APU state per native frame.
    // Do not permit an unpaced preview to outrun the audio callback.
    if (g_config.enable_audio) g_config.disable_frame_delay = false;
    g_config.autosave = false;
    g_config.features0 = 0;
    g_config.extended_aspect_ratio = 0;
    g_config.extend_y = false;
    g_config.enhanced_mode7 = false;
    g_config.no_sprite_limits = false;
  } else {
    LoadAssets();
    LoadLinkGraphics();
    ZeldaInitialize();
  }
  g_zenv.ppu->extraLeftRight = UintMin(g_config.extended_aspect_ratio, kPpuExtraLeftRight);
  g_snes_width = (g_config.extended_aspect_ratio * 2 + 256);
  g_snes_height = (g_config.extend_y ? 240 : 224);


  // Delay actually setting those features in ram until any snapshots finish playing.
  g_wanted_zelda_features = g_config.features0;

  g_ppu_render_flags = g_config.new_renderer * kPpuRenderFlags_NewRenderer |
                       g_config.enhanced_mode7 * kPpuRenderFlags_4x4Mode7 |
                       g_config.extend_y * kPpuRenderFlags_Height240 |
                       g_config.no_sprite_limits * kPpuRenderFlags_NoSpriteLimits;
  if (!g_ast_preview) {
    ZeldaEnableMsu(g_config.enable_msu);
    ZeldaSetLanguage(g_config.language);
  }

  if (g_config.fullscreen == 1)
    g_win_flags ^= SDL_WINDOW_FULLSCREEN_DESKTOP;
  else if (g_config.fullscreen == 2)
    g_win_flags ^= SDL_WINDOW_FULLSCREEN;

  // Window scale (1=100%, 2=200%, 3=300%, etc.)
  g_current_window_scale = (g_config.window_scale == 0) ? 2 : IntMin(g_config.window_scale, kMaxWindowScale);

  // audio_freq: Use common sampling rates (see user config file. values higher than 48000 are not supported.)
  if (g_config.audio_freq < 11025 || g_config.audio_freq > 48000)
    g_config.audio_freq = kDefaultFreq;

  // Currently, the SPC/DSP implementation only supports up to stereo.
  if (g_config.audio_channels < 1 || g_config.audio_channels > 2)
    g_config.audio_channels = kDefaultChannels;

  // audio_samples: power of 2
  if (g_config.audio_samples <= 0 || ((g_config.audio_samples & (g_config.audio_samples - 1)) != 0))
    g_config.audio_samples = kDefaultSamples;

  // set up SDL
  if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | (g_ast_preview && !g_config.enable_audio ? 0 : SDL_INIT_AUDIO)) != 0) {
    printf("Failed to init SDL: %s\n", SDL_GetError());
    return 1;
  }

  bool custom_size  = g_config.window_width != 0 && g_config.window_height != 0;
  int window_width  = custom_size ? g_config.window_width  : g_current_window_scale * g_snes_width;
  int window_height = custom_size ? g_config.window_height : g_current_window_scale * g_snes_height;

  if (g_config.output_method == kOutputMethod_OpenGL ||
      g_config.output_method == kOutputMethod_OpenGL_ES) {
    g_win_flags |= SDL_WINDOW_OPENGL;
    OpenGLRenderer_Create(&g_renderer_funcs, (g_config.output_method == kOutputMethod_OpenGL_ES));
  } else {
    g_renderer_funcs = kSdlRendererFuncs;
  }

  const char *window_title = g_ast_preview ? "Ancient Stone Tablets (development build)" : kWindowTitle;
  SDL_Window* window = SDL_CreateWindow(window_title, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, window_width, window_height, g_win_flags);
  if(window == NULL) {
    printf("Failed to create window: %s\n", SDL_GetError());
    return 1;
  }
  g_window = window;
  SDL_SetWindowHitTest(window, HitTestCallback, NULL);

  if (!g_renderer_funcs.Initialize(window))
    return 1;

  SDL_AudioDeviceID device = 0;
  SDL_AudioSpec want = { 0 }, have;
  if (!g_ast_preview) {
    g_audio_mutex = SDL_CreateMutex();
    if (!g_audio_mutex) Die("No mutex");
  }

  if (g_config.enable_audio) {
    want.freq = g_config.audio_freq;
    want.format = AUDIO_S16;
    want.channels = g_config.audio_channels;
    want.samples = g_config.audio_samples;
    want.callback = &AudioCallback;
    device = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (device == 0) {
      printf("Failed to open audio device: %s\n", SDL_GetError());
      return 1;
    }
    g_audio_channels = have.channels;
    g_frames_per_block = (534 * have.freq) / 32000;
    size_t block_bytes = g_frames_per_block * have.channels * sizeof(int16);
    g_audiobuffer = malloc(block_bytes);
    g_programmebuffer = programme ? malloc(block_bytes) : NULL;
    if (!g_audiobuffer || (programme && !g_programmebuffer)) {
      fprintf(stderr, "Could not allocate audio block buffers.\n");
      SDL_CloseAudioDevice(device);
      free(g_audiobuffer);
      free(g_programmebuffer);
      return 1;
    }
    // Start with an empty block without subtracting null pointers.
    g_audiobuffer_cur = g_audiobuffer_end = g_audiobuffer;
    if (programme) {
      if (!AstSoundLinkOpen(&g_ast_programme, programme->path, programme->offset_ms, have.freq)) {
        fprintf(stderr, "AST broadcast audio: invalid or unreadable PCM/WAV programme.\n");
        SDL_CloseAudioDevice(device);
        free(g_audiobuffer);
        free(g_programmebuffer);
        return 1;
      }
      if (programme->map && !AstSoundLinkLoadMap(&g_ast_programme, programme->map, programme->episode,
          !strcmp(programme->kind, "japanese-recording") ? 1 : 3)) {
        fprintf(stderr, "AST broadcast audio: invalid alignment map or media identity mismatch.\n");
        AstSoundLinkClose(&g_ast_programme);
        SDL_CloseAudioDevice(device);
        free(g_audiobuffer);
        free(g_programmebuffer);
        return 1;
      }
      AstSoundLinkSync(&g_ast_programme, g_ram[0x1ffff], WORD(g_ram[0x1fffa]));
      if (programme->map)
        printf("AST broadcast audio: %s, %u aligned interval(s).\n", programme->kind, g_ast_programme.segment_count);
      else printf("AST broadcast audio: %s, %u Hz, %u channel(s), minute-six offset %d ms.\n",
             programme->kind, g_ast_programme.rate, g_ast_programme.channels, programme->offset_ms);
    }
  }

  if (!g_ast_preview) {
    if (argc >= 1 && !g_run_without_emu)
      LoadRom(argv[0]);
#if defined(_WIN32)
    _mkdir("saves");
#else
    mkdir("saves", 0755);
#endif
    ZeldaReadSram();
  }

  for (int i = 0; i < SDL_NumJoysticks(); i++)
    OpenOneGamepad(i);

  bool running = true;
  int exit_status = 0;
  SDL_Event event;
  uint32 lastTick = SDL_GetTicks();
  uint32 curTick = 0;
  uint32 frameCtr = 0;
  bool audiopaused = true;
  bool ast_audio_waiting = false;
  uint32 ast_audio_wait_started = 0;

  if (g_ast_preview) {
    g_ast_counter_frequency = SDL_GetPerformanceFrequency();
    if (!AstHostCounterFrequencySupported(g_ast_counter_frequency))
      Die("AST: unsupported host counter frequency");
    g_ast_counter_epoch = SDL_GetPerformanceCounter();
    Sprite_SetAstCounterSource(AstDesktopCounterSample, NULL);
  }

  if (g_config.autosave)
    HandleCommand(kKeys_Load + 0, true);

  while(running) {
    while(SDL_PollEvent(&event)) {
      switch(event.type) {
      case SDL_CONTROLLERDEVICEADDED:
        OpenOneGamepad(event.cdevice.which);
        break;
      case SDL_CONTROLLERDEVICEREMOVED:
        CloseOneGamepad(event.cdevice.which);
        break;
      case SDL_CONTROLLERAXISMOTION:
        HandleGamepadAxisInput(event.caxis.which, event.caxis.axis, event.caxis.value);
        break;
      case SDL_CONTROLLERBUTTONDOWN:
      case SDL_CONTROLLERBUTTONUP: {
        int b = RemapSdlButton(event.cbutton.button);
        if (b >= 0)
          HandleGamepadInput(event.cbutton.which, b, event.type == SDL_CONTROLLERBUTTONDOWN);
        break;
      }
      case SDL_MOUSEWHEEL:
        if (SDL_GetModState() & KMOD_CTRL && event.wheel.y != 0)
          ChangeWindowScale(event.wheel.y > 0 ? 1 : -1);
        break;
      case SDL_MOUSEBUTTONDOWN:
        if (event.button.button == SDL_BUTTON_LEFT && event.button.state == SDL_PRESSED && event.button.clicks == 2) {
          if ((g_win_flags & SDL_WINDOW_FULLSCREEN_DESKTOP) == 0 && (g_win_flags & SDL_WINDOW_FULLSCREEN) == 0 && SDL_GetModState() & KMOD_SHIFT) {
            g_win_flags ^= SDL_WINDOW_BORDERLESS;
            SDL_SetWindowBordered(g_window, (g_win_flags & SDL_WINDOW_BORDERLESS) == 0);
          }
        }
        break;
      case SDL_WINDOWEVENT:
        if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
          for (unsigned i = 0; i < countof(g_keyboard_cmds); ++i) {
            unsigned cmd = g_keyboard_cmds[i];
            g_keyboard_cmds[i] = 0;
            if (cmd > kKeys_Controls_Last && !CommandHeld(cmd))
              HandleCommand(cmd, false);
          }
          RebuildDigitalInputs();
        }
        break;
      case SDL_KEYDOWN:
        HandleInput(event.key.keysym.sym, event.key.keysym.mod, true);
        break;
      case SDL_KEYUP:
        HandleInput(event.key.keysym.sym, event.key.keysym.mod, false);
        break;
      case SDL_QUIT:
        running = false;
        break;
      }
    }

    if (g_paused != audiopaused) {
      audiopaused = g_paused;
      // Do not repay elapsed pause time as a burst of logical frames.
      lastTick = SDL_GetTicks();
      if (device)
        SDL_PauseAudioDevice(device, audiopaused);
      // SDL device transitions may block. Re-anchor AST after the device
      // transition, not before it, so that delay is not paid back as game time.
      if (g_ast_preview) lastTick = SDL_GetTicks();
    }

    if (g_paused) {
      ast_audio_waiting = false;
      SDL_Delay(16);
      continue;
    }

    // Digital directions take precedence only while held. Do not destroy
    // the still-held stick state when there is no new axis event.
    int inputs = g_input1_state;
    if (!(inputs & 0xf0)) inputs |= g_gamepad_buttons;

    if (g_ast_preview && !running) break;
    SDL_LockMutex(g_audio_mutex);
    if (g_ast_programme.failed) {
      SDL_UnlockMutex(g_audio_mutex);
      fprintf(stderr, "AST broadcast audio: media read failed.\n");
      exit_status = 1;
      break;
    }
    // A synchronous SPC bank upload resets the command queue. Let the real
    // audio callback render all startup commands first, even if it is late.
    if (g_ast_preview && device && AstHostDesktopNeedsWorldAudio() && ZeldaApuHasPendingFrames()) {
      SDL_UnlockMutex(g_audio_mutex);
      uint32 now = SDL_GetTicks();
      if (!ast_audio_waiting) {
        ast_audio_waiting = true;
        ast_audio_wait_started = now;
      }
      if (now - ast_audio_wait_started >= 5000) {
        fprintf(stderr, "AST opening preview: startup audio device did not drain.\n");
        exit_status = 1;
        break;
      }
      lastTick = now;
      SDL_Delay(1);
      continue;
    }
    ast_audio_waiting = false;
    bool is_replay = false;
    bool frame_ok = true;
    AstBootResult ast_phase_before = kAstBootInvalidPhase;
    if (g_ast_preview) {
      ast_phase_before = ZeldaAstBootGetPhase();
      frame_ok = AstHostAdvanceDesktopFrame(inputs);
      if (frame_ok && device && !ZeldaAstEpisodeCompleted()) {
        ZeldaPushApuState();
        AstSoundLinkSync(&g_ast_programme, g_ram[0x1ffff], WORD(g_ram[0x1fffa]));
      }
    } else {
      is_replay = ZeldaRunFrame(inputs);
    }
    SDL_UnlockMutex(g_audio_mutex);
    if (!frame_ok) {
      fprintf(stderr, "AST: unsupported frame boundary: frame=%u boot_phase=%u->%u "
                      "module=$%02X/%02X/%02X screen=$%04X room=$%04X input=$%04X nmi=%u\n",
              (unsigned)frameCtr, (unsigned)ast_phase_before, (unsigned)ZeldaAstBootGetPhase(),
              (unsigned)main_module_index, (unsigned)submodule_index, (unsigned)subsubmodule_index,
              (unsigned)overworld_screen_index, (unsigned)dungeon_room_index, (unsigned)inputs,
              (unsigned)nmi_boolean);
      exit_status = 1;
      break;
    }

    // The native ending has committed SRAM and stopped NMI dispatch.
    // Exit via the normal final-save path; do not present or queue another frame.
    if (g_ast_preview && ZeldaAstEpisodeCompleted()) break;

    if (g_ast_preview && !AstHostFlushSave(false)) {
      exit_status = 1;
      break;
    }

    frameCtr++;

    if ((g_turbo ^ (is_replay & g_replay_turbo)) && (frameCtr & (g_turbo ? 0xf : 0x7f)) != 0) {
      continue;
    }

    DrawPpuFrameWithPerf();

    if (g_config.display_perf_title) {
      char title[60];
      snprintf(title, sizeof(title), "%s | FPS: %d", window_title, g_curr_fps);
      SDL_SetWindowTitle(g_window, title);
    }

    // if vsync isn't working, delay manually
    curTick = SDL_GetTicks();

    if (!g_config.disable_frame_delay) {
      static const uint8 delays[3] = { 17, 17, 16 }; // 60 fps
      lastTick += delays[frameCtr % 3];

      if (lastTick > curTick) {
        uint32 delta = lastTick - curTick;
        if (delta > 500) {
          lastTick = curTick - 500;
          delta = 500;
        }
//        printf("Sleeping %d\n", delta);
        SDL_Delay(delta);
      } else if (g_ast_preview || curTick - lastTick > 500) {
        // AST broadcast time follows logical frames, not a backlog of host
        // deadlines. Discard missed deadlines after a slow present or save.
        lastTick = curTick;
      }
    }
  }
  if (g_ast_preview && !exit_status && !AstHostFlushSave(true)) exit_status = 1;
  if (g_ast_preview && !exit_status && ZeldaAstEpisodeCompleted())
    puts("AST episode completed.");
  if (g_config.autosave)
    HandleCommand(kKeys_Save + 0, true);

  // clean sdl
  if (g_config.enable_audio) {
    SDL_PauseAudioDevice(device, 1);
    SDL_CloseAudioDevice(device);
  }

  while (g_gamepads) CloseOneGamepad(g_gamepads->id);
  AstSoundLinkClose(&g_ast_programme);
  SDL_DestroyMutex(g_audio_mutex);
  free(g_audiobuffer);
  free(g_programmebuffer);

  g_renderer_funcs.Destroy();

  SDL_DestroyWindow(window);
  SDL_Quit();
  //SaveConfigFile();
  return exit_status;
}

static void RenderDigit(uint8 *dst, size_t pitch, int digit, uint32 color, bool big) {
  static const uint8 kFont[] = {
    0x1c, 0x36, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x36, 0x1c,
    0x18, 0x1c, 0x1e, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7e,
    0x3e, 0x63, 0x60, 0x30, 0x18, 0x0c, 0x06, 0x03, 0x63, 0x7f,
    0x3e, 0x63, 0x60, 0x60, 0x3c, 0x60, 0x60, 0x60, 0x63, 0x3e,
    0x30, 0x38, 0x3c, 0x36, 0x33, 0x7f, 0x30, 0x30, 0x30, 0x78,
    0x7f, 0x03, 0x03, 0x03, 0x3f, 0x60, 0x60, 0x60, 0x63, 0x3e,
    0x1c, 0x06, 0x03, 0x03, 0x3f, 0x63, 0x63, 0x63, 0x63, 0x3e,
    0x7f, 0x63, 0x60, 0x60, 0x30, 0x18, 0x0c, 0x0c, 0x0c, 0x0c,
    0x3e, 0x63, 0x63, 0x63, 0x3e, 0x63, 0x63, 0x63, 0x63, 0x3e,
    0x3e, 0x63, 0x63, 0x63, 0x7e, 0x60, 0x60, 0x60, 0x30, 0x1e,
  };
  const uint8 *p = kFont + digit * 10;
  if (!big) {
    for (int y = 0; y < 10; y++, dst += pitch) {
      int v = *p++;
      for (int x = 0; v; x++, v >>= 1) {
        if (v & 1)
          ((uint32 *)dst)[x] = color;
      }
    }
  } else {
    for (int y = 0; y < 10; y++, dst += pitch * 2) {
      int v = *p++;
      for (int x = 0; v; x++, v >>= 1) {
        if (v & 1) {
          ((uint32 *)dst)[x * 2 + 1] = ((uint32 *)dst)[x * 2] = color;
          ((uint32 *)(dst+pitch))[x * 2 + 1] = ((uint32 *)(dst + pitch))[x * 2] = color;
        }
      }
    }
  }
}

static void RenderNumber(uint8 *dst, size_t pitch, int n, bool big) {
  char buf[32], *s;
  int i;
  sprintf(buf, "%d", n);
  for (s = buf, i = 2 * 4; *s; s++, i += 8 * 4)
    RenderDigit(dst + ((pitch + i + 4) << big), pitch, *s - '0', 0x404040, big);
  for (s = buf, i = 2 * 4; *s; s++, i += 8 * 4)
    RenderDigit(dst + (i << big), pitch, *s - '0', 0xffffff, big);
}

static void HandleCommand_Locked(uint32 j, bool pressed);

static const uint8 kKbdRemap[] = { 0, 4, 5, 6, 7, 2, 3, 8, 0, 9, 1, 10, 11 };

static unsigned ControlBit(unsigned cmd) {
  return cmd >= kKeys_Controls && cmd <= kKeys_Controls_Last ? 1u << kKbdRemap[cmd] : 0;
}

static void RebuildDigitalInputs(void) {
  // A physical input releasing must not cancel the same SNES button held
  // through another binding. Rebuild from press-time keyboard and pad state.
  unsigned inputs = 0;
  for (unsigned i = 0; i < countof(g_keyboard_cmds); ++i)
    inputs |= ControlBit(g_keyboard_cmds[i]);
  for (Gamepad *pad = g_gamepads; pad; pad = pad->next)
    for (unsigned i = 0; i < kGamepadBtn_Count; ++i)
      if (pad->held & (1u << i))
        inputs |= ControlBit(pad->commands[i]);
  g_input1_state = inputs;
}

static bool CommandHeld(unsigned cmd) {
  for (unsigned i = 0; i < countof(g_keyboard_cmds); ++i)
    if (g_keyboard_cmds[i] == cmd) return true;
  for (Gamepad *pad = g_gamepads; pad; pad = pad->next)
    for (unsigned i = 0; i < kGamepadBtn_Count; ++i)
      if ((pad->held & (1u << i)) && pad->commands[i] == cmd) return true;
  return false;
}

static void HandleCommand(uint32 j, bool pressed) {
  // Ordinary controller buttons are aggregated by the input handlers.
  assert(j > kKeys_Controls_Last);

  // Do not dispatch legacy save/load into the opening preview, even with SRAM output enabled.
  // Also reject cheats, reset, turbo and replay commands in the AST boot runtime.
  if (g_ast_preview && j != kKeys_Fullscreen && j != kKeys_Pause &&
      j != kKeys_WindowBigger && j != kKeys_WindowSmaller &&
      j != kKeys_DisplayPerf && j != kKeys_ToggleRenderer) return;

  if (j == kKeys_Turbo) {
    g_turbo = pressed;
    return;
  }

  // Everything that might access audio state
  // (like SaveLoad and Reset) must have the lock.
  SDL_LockMutex(g_audio_mutex);
  HandleCommand_Locked(j, pressed);
  SDL_UnlockMutex(g_audio_mutex);
}

void ZeldaApuLock() {
  SDL_LockMutex(g_audio_mutex);
}

void ZeldaApuUnlock() {
  SDL_UnlockMutex(g_audio_mutex);
}


static void HandleCommand_Locked(uint32 j, bool pressed) {
  if (!pressed)
    return;
  if (j <= kKeys_Load_Last) {
    SaveLoadSlot(kSaveLoad_Load, j - kKeys_Load);
  } else if (j <= kKeys_Save_Last) {
    SaveLoadSlot(kSaveLoad_Save, j - kKeys_Save);
  } else if (j <= kKeys_Replay_Last) {
    SaveLoadSlot(kSaveLoad_Replay, j - kKeys_Replay);
  } else if (j <= kKeys_LoadRef_Last) {
    SaveLoadSlot(kSaveLoad_Load, 256 + j - kKeys_LoadRef);
  } else if (j <= kKeys_ReplayRef_Last) {
    SaveLoadSlot(kSaveLoad_Replay, 256 + j - kKeys_ReplayRef);
  } else {
    switch (j) {
    case kKeys_CheatLife: PatchCommand('w'); break;
    case kKeys_CheatEquipment: PatchCommand('W'); break;
    case kKeys_CheatKeys: PatchCommand('o'); break;
    case kKeys_CheatWalkThroughWalls: PatchCommand('E'); break;
    case kKeys_ClearKeyLog: PatchCommand('k'); break;
    case kKeys_StopReplay: PatchCommand('l'); break;
    case kKeys_Fullscreen:
      g_win_flags ^= SDL_WINDOW_FULLSCREEN_DESKTOP;
      SDL_SetWindowFullscreen(g_window, g_win_flags & SDL_WINDOW_FULLSCREEN_DESKTOP);
      g_cursor = !g_cursor;
      SDL_ShowCursor(g_cursor);
      break;
    case kKeys_Reset:
      ZeldaReset(true);
      break;
    case kKeys_Pause: g_paused = !g_paused; break;
    case kKeys_PauseDimmed:
      g_paused = !g_paused;
      // SDL_RenderPresent may not be called more than once per frame.
      // Seems to work on Windows still. Temporary measure until it's fixed.
#ifdef _WIN32
      if (g_paused) {
        SDL_SetRenderDrawBlendMode(g_renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 159);
        SDL_RenderFillRect(g_renderer, NULL);
        SDL_RenderPresent(g_renderer);
      }
#endif
      break;
    case kKeys_ReplayTurbo: g_replay_turbo = !g_replay_turbo; break;
    case kKeys_WindowBigger: ChangeWindowScale(1); break;
    case kKeys_WindowSmaller: ChangeWindowScale(-1); break;
    case kKeys_DisplayPerf: g_display_perf ^= 1; break;
    case kKeys_ToggleRenderer: g_ppu_render_flags ^= kPpuRenderFlags_NewRenderer; break;
    case kKeys_VolumeUp:
    case kKeys_VolumeDown: HandleVolumeAdjustment(j == kKeys_VolumeUp ? 1 : -1); break;
    default: assert(0);
    }
  }
}

static void HandleInput(int keyCode, int keyMod, bool pressed) {
  if (keyCode & ~(SDLK_SCANCODE_MASK | 0x1ff)) return;
  unsigned i = (keyCode & 0x1ff) | (keyCode & SDLK_SCANCODE_MASK ? 0x200 : 0);
  unsigned j = g_keyboard_cmds[i];
  if (pressed) {
    if (j) {
      // Preserve the existing repeat behavior for non-controller commands.
      if (!ControlBit(j)) HandleCommand(j, true);
      return;
    }
    j = FindCmdForSdlKey(keyCode, keyMod);
    g_keyboard_cmds[i] = j;
  } else {
    g_keyboard_cmds[i] = 0;
  }
  if (ControlBit(j)) RebuildDigitalInputs();
  else if (j && (pressed || !CommandHeld(j))) HandleCommand(j, pressed);
}

static Gamepad *FindGamepad(SDL_JoystickID id) {
  for (Gamepad *pad = g_gamepads; pad; pad = pad->next)
    if (pad->id == id) return pad;
  return NULL;
}

static void OpenOneGamepad(int i) {
  if (!SDL_IsGameController(i)) return;
  SDL_GameController *controller = SDL_GameControllerOpen(i);
  if (!controller) {
    fprintf(stderr, "Could not open gamepad %d: %s\n", i, SDL_GetError());
    return;
  }
  SDL_JoystickID id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller));
  // Initial enumeration and DEVICEADDED may report the same controller.
  if (id < 0 || FindGamepad(id)) {
    SDL_GameControllerClose(controller);
    return;
  }
  Gamepad *pad = calloc(1, sizeof(*pad));
  if (!pad) {
    SDL_GameControllerClose(controller);
    Die("Out of memory opening gamepad");
  }
  pad->controller = controller;
  pad->id = id;
  pad->next = g_gamepads;
  g_gamepads = pad;
}

static void CloseOneGamepad(SDL_JoystickID id) {
  Gamepad **link = &g_gamepads;
  while (*link && (*link)->id != id) link = &(*link)->next;
  Gamepad *pad = *link;
  if (!pad) return;
  *link = pad->next;
  if (g_analog_gamepad == pad) {
    g_analog_gamepad = NULL;
    g_gamepad_buttons = 0;
  }
  RebuildDigitalInputs();
  // Do not release a command still held by the keyboard or another pad.
  for (unsigned i = 0; i < kGamepadBtn_Count; ++i) {
    unsigned cmd = pad->commands[i];
    if ((pad->held & (1u << i)) && cmd > kKeys_Controls_Last && !CommandHeld(cmd))
      HandleCommand(cmd, false);
  }
  SDL_GameControllerClose(pad->controller);
  free(pad);
}

static int RemapSdlButton(int button) {
  switch (button) {
  case SDL_CONTROLLER_BUTTON_A: return kGamepadBtn_A;
  case SDL_CONTROLLER_BUTTON_B: return kGamepadBtn_B;
  case SDL_CONTROLLER_BUTTON_X: return kGamepadBtn_X;
  case SDL_CONTROLLER_BUTTON_Y: return kGamepadBtn_Y;
  case SDL_CONTROLLER_BUTTON_BACK: return kGamepadBtn_Back;
  case SDL_CONTROLLER_BUTTON_GUIDE: return kGamepadBtn_Guide;
  case SDL_CONTROLLER_BUTTON_START: return kGamepadBtn_Start;
  case SDL_CONTROLLER_BUTTON_LEFTSTICK: return kGamepadBtn_L3;
  case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return kGamepadBtn_R3;
  case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return kGamepadBtn_L1;
  case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return kGamepadBtn_R1;
  case SDL_CONTROLLER_BUTTON_DPAD_UP: return kGamepadBtn_DpadUp;
  case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return kGamepadBtn_DpadDown;
  case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return kGamepadBtn_DpadLeft;
  case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return kGamepadBtn_DpadRight;
  default: return -1;
  }
}

static void HandleGamepadInput(SDL_JoystickID id, int button, bool pressed) {
  Gamepad *pad = FindGamepad(id);
  if (!pad || !!(pad->held & (1u << button)) == pressed) return;
  pad->held ^= 1u << button;
  if (pressed)
    pad->commands[button] = FindCmdForGamepadButton(button, pad->held);
  unsigned cmd = pad->commands[button];
  if (!pressed) pad->commands[button] = 0;
  if (ControlBit(cmd))
    RebuildDigitalInputs();
  else if (cmd && (pressed || !CommandHeld(cmd)))
    HandleCommand(cmd, pressed);
}

static void HandleVolumeAdjustment(int volume_adjustment) {
#if SYSTEM_VOLUME_MIXER_AVAILABLE
  int current_volume = GetApplicationVolume();
  int new_volume = IntMin(IntMax(0, current_volume + volume_adjustment * 5), 100);
  SetApplicationVolume(new_volume);
  printf("[System Volume]=%i\n", new_volume);
#else
  g_sdl_audio_mixer_volume = IntMin(IntMax(0, g_sdl_audio_mixer_volume + volume_adjustment * (SDL_MIX_MAXVOLUME >> 4)), SDL_MIX_MAXVOLUME);
  printf("[SDL mixer volume]=%i\n", g_sdl_audio_mixer_volume);
#endif
}

// Approximates atan2(y, x) normalized to the [0,4) range
// with a maximum error of 0.1620 degrees
// normalized_atan(x) ~ (b x + x^2) / (1 + 2 b x + x^2)
static float ApproximateAtan2(float y, float x) {
  uint32 sign_mask = 0x80000000;
  float b = 0.596227f;
  // Extract the sign bits
  uint32 ux_s = sign_mask & *(uint32 *)&x;
  uint32 uy_s = sign_mask & *(uint32 *)&y;
  // Determine the quadrant offset
  float q = (float)((~ux_s & uy_s) >> 29 | ux_s >> 30);
  // Calculate the arctangent in the first quadrant
  float bxy_a = b * x * y;
  if (bxy_a < 0.0f) bxy_a = -bxy_a;  // avoid fabs
  float num = bxy_a + y * y;
  float atan_1q = num / (x * x + bxy_a + num + 0.000001f);
  // Translate it to the proper quadrant
  uint32_t uatan_2q = (ux_s ^ uy_s) | *(uint32 *)&atan_1q;
  return q + *(float *)&uatan_2q;
}

static void HandleGamepadAxisInput(int gamepad_id, int axis, int value) {
  Gamepad *pad = FindGamepad(gamepad_id);
  if (!pad) return;
  if (axis == SDL_CONTROLLER_AXIS_LEFTX || axis == SDL_CONTROLLER_AXIS_LEFTY) {
    *(axis == SDL_CONTROLLER_AXIS_LEFTX ? &pad->x : &pad->y) = value;
    // Preserve the shared single-player stick selection policy, but retain
    // each device's actual axes and clear ownership on disconnection.
    if (g_analog_gamepad != pad) {
      if (g_analog_gamepad && value > -16000 && value < 16000) return;
      g_analog_gamepad = pad;
    }
    int buttons = 0;
    if ((int64)pad->x * pad->x + (int64)pad->y * pad->y >= 10000 * 10000) {
      // in the non deadzone part, divide the circle into eight 45 degree
      // segments rotated by 22.5 degrees that control which direction to move.
      // todo: do this without floats?
      static const uint8 kSegmentToButtons[8] = {
        1 << 4,           // 0 = up
        1 << 4 | 1 << 7,  // 1 = up, right
        1 << 7,           // 2 = right
        1 << 7 | 1 << 5,  // 3 = right, down
        1 << 5,           // 4 = down
        1 << 5 | 1 << 6,  // 5 = down, left
        1 << 6,           // 6 = left
        1 << 6 | 1 << 4,  // 7 = left, up
      };
      uint8 angle = (uint8)(int)(ApproximateAtan2(pad->y, pad->x) * 64.0f + 0.5f);
      buttons = kSegmentToButtons[(uint8)(angle + 16 + 64) >> 5];
    }
    g_gamepad_buttons = buttons;
  } else if ((axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT || axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT)) {
    if (value < 12000 || value >= 16000)  // hysteresis
      HandleGamepadInput(gamepad_id, axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? kGamepadBtn_L2 : kGamepadBtn_R2, value >= 12000);
  }
}

static bool LoadRom(const char *filename) {
  size_t length = 0;
  uint8 *file = ReadWholeFile(filename, &length);
  if(!file) Die("Failed to read file");
  bool result = EmuInitialize(file, length);
  free(file);
  return result;
}

static bool ParseLinkGraphics(uint8 *file, size_t length) {
  if (length < 27 || memcmp(file, "ZSPR", 4) != 0)
    return false;
  uint32 pixel_offs = DWORD(file[9]);
  uint32 pixel_length = WORD(file[13]);
  uint32 palette_offs = DWORD(file[15]);
  uint32 palette_length = WORD(file[19]);
  if ((uint64)pixel_offs + pixel_length > length ||
      (uint64)palette_offs + palette_length > length ||
      pixel_length != 0x7000)
    return false;
  if (kPalette_ArmorAndGloves_SIZE != 150 || kLinkGraphics_SIZE != 0x7000)
    Die("ParseLinkGraphics: Invalid asset sizes");
  memcpy(kLinkGraphics, file + pixel_offs, 0x7000);
  if (palette_length >= 120)
    memcpy(kPalette_ArmorAndGloves, file + palette_offs, 120);
  if (palette_length >= 124)
    memcpy(kGlovesColor, file + palette_offs + 120, 4);
  return true;
}

static void LoadLinkGraphics() {
  if (g_config.link_graphics) {
    fprintf(stderr, "Loading Link Graphics: %s\n", g_config.link_graphics);
    size_t length = 0;
    uint8 *file = ReadWholeFile(g_config.link_graphics, &length);
    if (file == NULL || !ParseLinkGraphics(file, length))
      Die("Unable to load file");
    free(file);
  }
}


static void LoadAssets() {
  size_t length = 0;
  uint8 *data = ReadWholeFile("zelda3_assets.dat", &length);
  if (!data) {
    size_t bps_length, bps_src_length;
    uint8 *bps, *bps_src;
    bps = ReadWholeFile("zelda3_assets.bps", &bps_length);
    if (!bps)
      Die("Failed to read zelda3_assets.dat. Please see the README for information about how you get this file.");
    bps_src = ReadWholeFile("zelda3.sfc", &bps_src_length);
    if (!bps_src)
      Die("Missing file: zelda3.sfc");
    data = ApplyBps(bps_src, bps_src_length, bps, bps_length, &length);
    if (!data)
      Die("Unable to apply zelda3_assets.bps. Please make sure you got the right version of 'zelda3.sfc'");
  }

  if (!ZeldaInstallAssetPack(data, length))
    Die("Invalid or corrupt assets file");

  if (g_config.features0 & kFeatures0_DimFlashes) { // patch dungeon floor palettes
    kPalette_DungBgMain[0x484] = 0x70;
    kPalette_DungBgMain[0x485] = 0x95;
    kPalette_DungBgMain[0x486] = 0x57;
  }
}

// Go some steps up and find zelda3.ini
static void SwitchDirectory() {
  char buf[4096];
  if (!getcwd(buf, sizeof(buf) - 32))
    return;
  size_t pos = strlen(buf);

  for (int step = 0; pos != 0 && step < 3; step++) {
    memcpy(buf + pos, "/zelda3.ini", 12);
    FILE *f = fopen(buf, "rb");
    if (f) {
      fclose(f);
      buf[pos] = 0;
      if (step != 0) {
        printf("Found zelda3.ini in %s\n", buf);
        int err = chdir(buf);
        (void)err;
      }
      return;
    }
    pos--;
    while (pos != 0 && buf[pos] != '/' && buf[pos] != '\\')
      pos--;
  }
}
