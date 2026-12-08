// Consecutive runtime bank switches from independent resets. Actual CPU/SPC
// handshake, with explicit logical timer increments and a shared 64-sample cadence.
// No DSP-time advance during the serial upload itself; no snapshot copying.
#include "src/spc_player.c"
#include "snes/apu.h"
#include "snes/cpu.h"
#include "snes/snes.h"
#include "src/zelda_rtl.h"
#include "src/audio.h"

static uint8 rom[0x100000];
static AstStartupSpcBank bank;
static Apu *apu;
static SpcPlayer *native;
static DspRegWriteHistory hist;
static unsigned instructions, compares, dsp_writes, volume_writes;
static unsigned song, tick;
static unsigned cpu_instructions, transfers, writes, lock_depth, locks;
static unsigned long long pcm_values, pcm_nonzero;
static uint8_t ram[0x20000];
uint8 g_ram[0x20000];
ZeldaEnv g_zenv;
static Snes dummy;
static bool pending, in_tick, transfer_tick, completed;
static unsigned cadence, phase, min_sp;
bool ZeldaAstOriginalCampaign(void) { return true; }
void ZeldaApuLock(void) { assert(!lock_depth); lock_depth++; locks++; }
void ZeldaApuUnlock(void) { assert(lock_depth == 1); lock_depth--; }
void HookedFunctionRts(int l) { (void)l; abort(); }
static AstDungeonSpcBank dungeon;

static void Init(void) {
  apu_reset(apu);
  apu->romReadable = false;
  ZeldaAstInitializeSpc();
  SpcPlayer_CopyVariablesToRam(native);
  assert(native->original_ast);
  // Load original stream independently; no native state copied to reference.
  const uint8 *p = rom + 0xc8000;
  while (p[0] || p[1]) {
    unsigned len = p[0] | p[1] << 8, dest = p[2] | p[3] << 8;
    assert(dest + len <= 65536 && p + 4 + len <= rom + sizeof(rom));
    memcpy(apu->ram + dest, p + 4, len);
    p += 4 + len;
  }
  apu->spc->pc = 0x0800;
  unsigned n = 0;
  while (apu->spc->pc != 0x0873 && n++ < 100000) spc_runOpcode(apu->spc);
  assert(apu->spc->pc == 0x0873);
  instructions += n;
}

static void CheckByte(unsigned a) {
  if (apu->ram[a] != native->ram[a]) {
    fprintf(stderr, "SPC RAM %04x: %02x != %02x, iteration %u song %u tick %u\n", a, apu->ram[a], native->ram[a], compares,song,tick);
    abort();
  }
}

static void CheckTick(void) {
  SpcPlayer_CopyVariablesToRam(native);
  assert(apu->hist.count < 256 && hist.count < 256);
  if (apu->hist.count != hist.count || memcmp(apu->hist.addr, hist.addr, hist.count) ||
      memcmp(apu->hist.val, hist.val, hist.count)) {
    fprintf(stderr, "DSP trace differs at iteration %u song %u tick %u: %u vs %u writes\n", compares,song,tick,apu->hist.count,hist.count);
    for(unsigned i=0;i<apu->hist.count||i<hist.count;i++) fprintf(stderr,"%u: %02x=%02x vs %02x=%02x\n",i,apu->hist.addr[i],apu->hist.val[i],hist.addr[i],hist.val[i]);
    for(int c=0;c<8;c++) fprintf(stderr,"ch%d pan %04x %04x add %04x %04x vol %02x %02x ticks %02x %02x\n",c,WORD(apu->ram[0x330+c*2]),native->channel[c].pan_value,WORD(apu->ram[0x340+c*2]),native->channel[c].pan_add_per_tick,apu->ram[0x321+c*2],native->channel[c].final_volume,apu->ram[0x91+c*2],native->channel[c].pan_num_ticks);
    abort();
  }
  // Explicit persistent command, timing, echo, and voice fields. This
  // is not a full RAM comparison; CPU scratch and unmapped state are
  // outside this probe's scope.
  static const unsigned fields[] = {
    0,1,2,3,4,5,6,7,8,9,10,11,0x1a,0x43,0x47,0x51,
    0x3cb,0x3cd,0x3cf,0x45,0x46,0x48,0x49,0x4a,0x4b,0x4c,
    0x4d,0x4e,0x3c7,0x3cc,0x3ce,0x3e0,0x3e3,0x3e4,0x3e5,
  };
  for (unsigned i = 0; i < countof(fields); i++) CheckByte(fields[i]);
  for (unsigned a = 0x360; a < 0x3c0; a++) CheckByte(a);
  for (unsigned a = 0x3d0; a < 0x3e0; a += 2) CheckByte(a);
  // Song order, tempo, volume, echo fade and per-voice sequencer fields.
  for (unsigned a = 0x40; a <= 0x42; a++) CheckByte(a);
  for (unsigned a = 0x50; a <= 0x6a; a++) CheckByte(a);
  CheckByte(0xc); CheckByte(0x1b); CheckByte(0x3ca); CheckByte(0x3e1);
  for (unsigned a = 0x30; a < 0x40; a++) CheckByte(a);
  for (unsigned a = 0x70; a < 0xd0; a++) CheckByte(a);
  for (unsigned a = 0x200; a < 0x250; a++) CheckByte(a);
  for (unsigned a = 0x280; a < 0x360; a++) CheckByte(a);
  assert(!memcmp(apu->dsp->ram, native->dsp->ram, 128));
  dsp_writes += hist.count;
  for (unsigned i = 0; i < hist.count; i++)
    if ((hist.addr[i] & 15) <= 1) volume_writes++;
  // Quantize both sequencers to the same 64-sample cadence. The reference
  // uses real SPC instructions and serial upload but no elapsed DSP time
  // inside the handshake. Compare actual independently rendered samples.
  for (unsigned i=0;i<64;i++) { dsp_cycle(apu->dsp); dsp_cycle(native->dsp); }
  assert(apu->dsp->sampleOffset==64 && native->dsp->sampleOffset==64);
  assert(!memcmp(apu->dsp->sampleBuffer,native->dsp->sampleBuffer,128*sizeof(int16_t)));
  for(unsigned i=0;i<128;i++) if(apu->dsp->sampleBuffer[i])pcm_nonzero++;
  pcm_values+=128;
  apu->dsp->sampleOffset=native->dsp->sampleOffset=0;
  compares++;
}


static void Step(void) {
  assert(apu->spc->pc == 0x0873);
  apu->hist.count = hist.count = 0;
  apu->timer[0].counter = 1;
  unsigned n=0;
  do { spc_runOpcode(apu->spc); n++; } while (apu->spc->pc != 0x0873 && n < 100000);
  assert(n < 100000); instructions += n;
  Spc_Loop_Part2(native,1); Spc_Loop_Part1(native); CheckTick();
  tick++;
}
static void Tick(void) {
  if (!pending || completed || ++phase != cadence) return;
  phase=0;
  if (apu->spc->pc == 0x0873) {
    if (in_tick) {
      CheckTick(); tick++;
      if (transfer_tick) { completed=true; transfers++; return; }
    }
    apu->hist.count = hist.count = 0;
    apu->timer[0].counter = 1;
    in_tick=true;
    transfer_tick = native->new_value_from_snes[0]==0xff &&
                    native->main_tempo_accum + HIBYTE(native->tempo) >= 256;
    if (transfer_tick) {
      assert(Spc_Loop_AdvanceTimers(native,1));
      // Native synchronous transaction occurs at the original command
      // boundary. The real reference CPU and SPC finish the handshake.
      ZeldaAstLoadDungeonSpcIfNeeded();
      ReadPortFromSnes(native,0); Spc_Loop_Part1(native);
    } else {
      Spc_Loop_Part2(native,1); Spc_Loop_Part1(native);
    }
  }
  spc_runOpcode(apu->spc); instructions++;
}
uint8_t snes_cpuRead(Snes *s, uint32_t a) {
  (void)s; Tick(); unsigned b=a>>16,o=a&65535;
  if (b==0x7e||b==0x7f) return ram[a-0x7e0000];
  if ((b&127)<0x40 && o<0x2000) return ram[o];
  if ((b&127)<0x40 && o>=0x2140&&o<=0x2143) return apu->outPorts[o-0x2140];
  size_t p=(b&127)*32768u+(o&32767);
  assert(o>=0x8000&&p<sizeof(rom)); return rom[p];
}
void snes_cpuWrite(Snes *s,uint32_t a,uint8_t v) {
  (void)s; Tick(); unsigned b=a>>16,o=a&65535;
  if (b==0x7e||b==0x7f) {ram[a-0x7e0000]=v;return;}
  if ((b&127)<0x40&&o<0x2000) {ram[o]=v;return;}
  assert((b&127)<0x40);
  if(o>=0x2140&&o<=0x2143) {
    writes++; apu->inPorts[o-0x2140]=v;
    if(o==0x2140&&v==0xff&&!pending) {
      assert(apu->spc->pc==0x0873);
      native->input_ports[0]=v; pending=true;
    }
    return;
  }
  assert(o==0x4200||o==0x420c);
}
static void RunBank(unsigned q, bool upload) {
  assert(apu->spc->pc==0x0873);
  ram[0x132]=g_ram[0x132]=q;
  pending=in_tick=transfer_tick=completed=false;
  unsigned old_writes=writes,old_locks=locks,old_transfers=transfers;
  Cpu c={0}; c.mem=&dummy;c.k=c.db=0x82;c.pc=0x9bfc;c.mf=c.xf=c.i=true;
  c.sp=0x1fd;ram[0x1fe]=0xff;ram[0x1ff]=0x7f;
  unsigned n=0;
  while(!(c.k==0x82&&c.pc==0x8000)&&n<5000000) {
    cpu_runOpcode(&c);n++;if(c.sp<min_sp)min_sp=c.sp;
  }
  assert(n<5000000&&c.sp==0x1ff);cpu_instructions+=n;
  if(upload) {
    assert(pending); for(n=0;!completed&&n<100000;n++)Tick();
    assert(completed&&transfers==old_transfers+1&&writes>old_writes&&locks==old_locks+1);
  } else {
    assert(!pending && writes==old_writes);
    ZeldaAstLoadDungeonSpcIfNeeded();
    assert(locks==old_locks && transfers==old_transfers);
  }
  for(unsigned i=0;i<sizeof(ram);i++)if(i<=min_sp||i>=0x200)assert(ram[i]==g_ram[i]);
  assert(!lock_depth);
}
int main(int argc,char **argv) {
  assert(argc==2);FILE *f=fopen(argv[1],"rb");
  assert(f&&fread(rom,1,sizeof(rom),f)==sizeof(rom)&&fgetc(f)==EOF);fclose(f);
  assert(SpcPlayer_ExtractAstStartupBank(rom,sizeof(rom),&bank));
  assert(ZeldaConfigureAstOverworldSpc(rom,sizeof(rom)));
  assert(SpcPlayer_ExtractAstDungeonBank(rom,sizeof(rom),&dungeon));
  apu=apu_init();native=SpcPlayer_Create();native->reg_write_history=&hist;g_zenv.player=native;
  unsigned sequences=0,skips=0;
  for(cadence=1;cadence<=3;cadence++)for(unsigned fixture=0;fixture<4;fixture++) {
    memset(ram,0,sizeof(ram));memset(g_ram,0,sizeof(g_ram));min_sp=0x1ff;phase=0;
    Init();tick=0;
    // The original outdoor stream changes only 45 bytes, not the song
    // table. Once the dungeon bank is installed, only its populated song
    // entries are legal even after the original outdoor upload.
    for(unsigned stage=0;stage<5;stage++) {
      static const unsigned startup_song[]={2,3,8,15};
      static const unsigned dungeon_song[]={11,16,22,27};
      song=stage==0?startup_song[fixture]:dungeon_song[(fixture+stage-1)%4];
      apu->inPorts[0]=native->input_ports[0]=song;
      if(fixture&1)apu->inPorts[1]=native->input_ports[1]=1;
      if(fixture&2)apu->inPorts[2]=native->input_ports[2]=0x41;
      for(unsigned i=0;i<512;i++) {
        if(i==180)apu->inPorts[3]=native->input_ports[3]=0x82;
        Step();
      }
      if(stage==4)break;
      RunBank(0xff,false);skips++;
      RunBank(stage&1?3:0x10,true);
      assert(g_ram[0x136]==(stage&1?0:1));
      // Verify repeated route skips with a live already-selected bank.
      RunBank(stage&1?3:0x10,false);skips++;
    }
    sequences++;
  }
  assert(transfers==48 && skips==96 && pcm_values==(unsigned long long)compares*128 && pcm_nonzero>0);
  printf("sequences=%u comparisons=%u transfers=%u skips=%u spc_instructions=%u cpu_instructions=%u dsp_writes=%u port_writes=%u pcm_values=%llu nonzero=%llu\n",sequences,compares,transfers,skips,instructions,cpu_instructions,dsp_writes,writes,pcm_values,pcm_nonzero);
  apu_free(apu);dsp_free(native->dsp);free(native);
}
