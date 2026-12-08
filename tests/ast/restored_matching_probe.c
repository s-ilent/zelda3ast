// Restored AST host callback verification. Fixture seeding is confined to
// setup; no state copying or reference-only advance after matching starts.
#define main previous_compare_main
#include "compare_probe.c"
#undef main
int main(int argc, char **argv) {
  assert(argc == 5 || argc == 6);
  size_t size, asize;
  uint8 *rom = ReadWholeFile(argv[1], &size), *assets = ReadWholeFile(argv[2], &asize);
  assert(rom && assets && ZeldaInstallAssetPack(assets, asize));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(EmuInitializeAstReference(rom, size));
  unsigned week = rom[0x7fd2] - '0';
  assert(Sprite_ConfigureAst(rom, size, week, true));
  assert(ZeldaConfigureAstCampaign(rom, size, week));
  bool post = !strcmp(argv[3], "post-logo");
  assert(post || !strcmp(argv[3], "pre-logo"));
  bool corrupt = !strcmp(argv[4], "corrupt"), boundary = !strcmp(argv[4], "boundary");
  bool record = !strcmp(argv[4], "record"), replay = !strcmp(argv[4], "replay");
  assert(corrupt || boundary || record || replay || !strcmp(argv[4], "normal"));
  assert((record || replay) == (argc == 6));
  assert(!EmuStartAstFrameMatching());
  assert(EmuRunReferenceFrame(0, 1));
  unsigned reference_steps = 1;
  if (post) {
    // Reference-only preparation: never count this as native presentation.
    while (!(g_snes->cpu->k == 0x80 && g_snes->cpu->pc == 0x8088 &&
             g_snes->ram[0x10] == 0 && g_snes->ram[0x11] == 1 && g_snes->ram[0xb0] == 2)) {
      assert(reference_steps++ < 1000);
      assert(EmuRunReferenceFrame(reference_steps % 20 == 1 ? 0x108 : 0, 1));
    }
  }
  assert(EmuAttachAstComparison()); // single explicit initial fixture seed
  assert(g_snes->ram[0x10] == 0 && g_snes->ram[0x11] == (post ? 1 : 0));
  assert(g_snes->ram[0xb0] == (post ? 2 : 0));
  setvbuf(stdout, NULL, _IOLBF, 0);
  printf("SEED,%u,%s,%u,%02x%04x\n",week,argv[3],reference_steps,g_snes->cpu->k,g_snes->cpu->pc);
  g_ram[0x1db20] ^= 1;
  uint8 changed = g_ram[0x1db20];
  assert(!EmuStartAstFrameMatching());
  assert(g_ram[0x1db20] == changed && g_snes->ram[0x1db20] != changed);
  g_ram[0x1db20] ^= 1;
  assert(EmuStartAstFrameMatching());
  assert(!EmuStartAstFrameMatching() && !EmuAttachAstComparison());
  unsigned frames = post ? 4 : 1;
  // Malformed StateRecorder input logs must be rejected without changing
  // the initialized fixture or recorder. No snapshot or patch commands.
  const uint8 invalid_patch[] = {0xc0, 0, 0, 0};
  const uint8 truncated[] = {0x0f};
  const uint8 out_of_range[] = {0x04};
  assert(!ZeldaAstStartInputReplay((MemBlk){invalid_patch, sizeof invalid_patch}, frames));
  assert(!ZeldaAstStartInputReplay((MemBlk){truncated, sizeof truncated}, frames));
  assert(!ZeldaAstStartInputReplay((MemBlk){out_of_range, sizeof out_of_range}, frames));
  if (replay) {
    size_t log_size;
    uint8 *log = ReadWholeFile(argv[5], &log_size);
    assert(log && ZeldaAstStartInputReplay((MemBlk){log, log_size}, frames));
    free(log);
  }
  static const uint16 inputs[] = {0x0080, 0x0020, 0x0000, 0x0040};
  for (unsigned f = 1; f <= frames; f++) {
    assert(ZeldaRunFrame(record ? inputs[f-1] : 0) == replay);
    assert(EmuAstMatchedFrames() == f);
    EmuAstCompareResult result = EmuAstLastMatchedFrame();
    assert(result.status == kAstCompare_IntroScratchOnly);
    assert(!result.count[1] && !result.count[2] && !result.count[3] && !result.count[4]);
    unsigned expected[] = {7,week == 1 ? 17 : 18,17,13};
    assert(result.count[0] == expected[f-1]);
    assert(g_snes->cpu->k == 0x80 && g_snes->cpu->pc == 0x8088);
    unsigned reversed = 0, bits = record || replay ? inputs[f-1] : 0;
    for (unsigned i = 0; i < 16; ++i, bits >>= 1) reversed = (reversed << 1) | (bits & 1);
    assert(joypad1L_last == (reversed & 255) && joypad1H_last == (reversed >> 8));
    assert(g_ram[0] == (reversed & 255) && g_ram[1] == (reversed >> 8));
    printf("AST_MATCH,%u,%s,%u,%u,%u,%u,%02x%04x,%02x,%02x,%02x\n",week,argv[3],f,EmuAstMatchedFrames(),result.status,result.count[0],g_snes->cpu->k,g_snes->cpu->pc,g_ram[0x10],g_ram[0x11],g_ram[0xb0]);
    if (record || replay) {
      printf("INPUT_STATE,%u,%04x,%08x,%08x,%08x,%08x,%08x\n", f, inputs[f-1], digest(g_ram, 0x20000),
             digest(g_zenv.sram, 0x4000), digest(g_zenv.ppu->vram, sizeof g_zenv.ppu->vram),
             digest(g_zenv.ppu->cgram, sizeof g_zenv.ppu->cgram), digest(g_zenv.ppu->oam, sizeof g_zenv.ppu->oam));
    }
  }
  if (record) {
    MemBlk log; uint32 recorded_frames;
    assert(ZeldaAstGetInputRecording(&log, &recorded_frames) && recorded_frames == frames && log.size);
    FILE *file = fopen(argv[5], "wb"); assert(file);
    assert(fwrite(log.ptr, 1, log.size, file) == log.size);
    assert(!fclose(file));
  }
  if (corrupt) {
    g_ram[0x1db20] ^= 1;
    ZeldaRunFrame(0);
    return 2; // must not return
  }
  if (boundary) {
    ZeldaRunFrame(0);
    return 2;
  }
  EmuShutdownReference();
  assert(!EmuStartAstFrameMatching() && EmuAstMatchedFrames() == 0);
  return 0;
}
