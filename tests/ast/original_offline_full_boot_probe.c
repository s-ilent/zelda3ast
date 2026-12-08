#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/ast_boot.h"
#include "src/ast_rom.h"
#include "src/ast_save.h"
#include "src/spc_player.h"
#include "src/audio.h"
#include "src/misc.h"
#include "src/messaging.h"
#include <assert.h>

static bool audio_bus, original_map;
static const uint8 *supplement;
static unsigned port_writes;
// Observe only the actual zero-source animated/item transfers during NMI.
static bool capture_dma;
static unsigned captured, retained, targets[3], sources[3], max_vram_diffs;
static const unsigned lengths[]={0x400,0x20,0x20};
static uint16 native_words[3][0x200], reference_words[3][0x200];
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
void __real_cart_write(Cart *, uint8_t, uint16_t, uint8_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t bank, uint16_t addr) {
  if (supplement && bank >= 0x4a && bank <= 0x4f && addr >= 0x8000)
    return supplement[(bank - 0x20)*0x8000u + (addr & 0x7fff)];
  if (original_map && bank >= 0x10 && bank <= 0x12 && addr >= 0x5000 && addr < 0x6000)
    return c->ram[(bank - 0x10)*0x1000 + addr - 0x5000];
  return __real_cart_read(c, bank, addr);
}
void __wrap_cart_write(Cart *c, uint8_t bank, uint16_t addr, uint8_t value) {
  if (original_map && bank >= 0x10 && bank <= 0x12 && addr >= 0x5000 && addr < 0x6000) {
    c->ram[(bank - 0x10)*0x1000 + addr - 0x5000] = value; return;
  }
  __real_cart_write(c, bank, addr, value);
}
uint8_t __real_snes_cpuRead(Snes *,uint32_t);
void __real_snes_cpuWrite(Snes *,uint32_t,uint8_t);
static bool IsModem(uint32_t a) {
  return ((a>>16)&0x7f)<0x40 && (a&0xffff)>=0x2188 && (a&0xffff)<=0x219f;
}
uint8_t __wrap_snes_cpuRead(Snes *s,uint32_t a) {
  if(audio_bus)apu_cycle(s->apu);
  if(IsModem(a))return s->openBus=0;
  return __real_snes_cpuRead(s,a);
}
void __wrap_snes_cpuWrite(Snes *s,uint32_t a,uint8_t v) {
  if(audio_bus)apu_cycle(s->apu);
  if(IsModem(a))return;
  if(audio_bus && ((a>>16)&0x7f)<0x40 && (a&0xffff)>=0x2140&&(a&0xffff)<=0x2143)port_writes++;
  __real_snes_cpuWrite(s,a,v);
}
static unsigned minsp=0x1ff;
static unsigned RunUntil(Snes *s,unsigned target) {
  Cpu *c=s->cpu;unsigned n=0;
  do { assert(++n<5000000);cpu_runOpcode(c);while(s->dma->dmaBusy){
    if(capture_dma)for(unsigned ch=0;ch<8;ch++){
      DmaChannel *d=&s->dma->channel[ch];if(!d->dmaActive)continue;
      if(d->aBank==0x7e&&!d->aAdr&&d->bAdr==0x18&&d->mode==1&&!d->fromB){
        for(unsigned slot=0;slot<3;slot++)if(s->ppu->vramPointer==targets[slot]&&d->size==lengths[slot]){
          assert(!sources[slot]&&!(captured&(1u<<slot)));
          memcpy(reference_words[slot],s->ram,lengths[slot]);captured|=1u<<slot;
        }
      }
      break;
    }
    dma_doDma(s->dma);
  }if(c->sp<minsp)minsp=c->sp; }
  while(((unsigned)c->k<<16|c->pc)!=target);
  if (target == 0x808088) assert(c->sp == 0x1ff);
  return n;
}
static void PreparePlatformSpc(Snes *target, uint8 *original, size_t size) {
  uint8 platform_ram[0x20000]; Snes *platform=snes_init(platform_ram);
  cart_load(platform->cart,1,original,size,0x4000);snes_reset(platform,true);
  Cpu *c=platform->cpu;c->k=c->db=0x80;c->pc=0x894d;c->e=false;c->mf=c->xf=c->i=true;
  c->sp=0x1fd;platform_ram[0x1fe]=0xff;platform_ram[0x1ff]=0x7f;
  audio_bus=true;RunUntil(platform,0x808000);
  for(unsigned n=0;platform->apu->romReadable||platform->apu->spc->pc!=0x0873||platform->apu->cpuCyclesLeft;n++){
    assert(n<100000);apu_cycle(platform->apu);
  }
  audio_bus=false; Apu *empty=target->apu;target->apu=platform->apu;platform->apu=empty;snes_free(platform);
}
static void CheckPlatform(const uint8 *r,unsigned w) {
  assert(r[0x1ffec]==1 && r[0x1fff9]==w && r[0x1ffff]==6);
  assert(WORD(r[0x1fff0])==0 && WORD(r[0x1fff2])==0x5555);
  assert(WORD(r[0x1fffa])==0x0e19 && WORD(r[0x1fffc])==0);
}
static bool Scratch(unsigned j) {
  return j<16 || j==0x74||j==0x75||j==0x7d||j==0x7e||j==0xbd||(j>=0xc8&&j<=0xcd)||(j>minsp&&j<=0x1ff);
}
static void CheckOpeningVram(Snes *s) {
  unsigned count=0;
  for(unsigned j=0;j<0x8000;j++)if(g_zenv.vram[j]!=s->ppu->vram[j]){
    count++;int slot=-1;
    for(unsigned k=0;k<3;k++)if((retained&(1u<<k))&&j>=targets[k]&&j<targets[k]+lengths[k]/2)slot=k;
    assert(slot>=0);unsigned off=j-targets[slot];
    assert(g_zenv.vram[j]==native_words[slot][off]&&s->ppu->vram[j]==reference_words[slot][off]);
    unsigned diff=native_words[slot][off]^reference_words[slot][off];
    for(unsigned b=0;b<2;b++)if(diff&(0xffu<<(8*b)))assert(Scratch(2*off+b));
  }
  if(count>max_vram_diffs)max_vram_diffs=count;
}
static void CheckMem(Snes *s,bool vram,unsigned frame) {
  uint8 *r=s->ram; unsigned raw=0,out=0;
  for(unsigned j=0;j<0x20000;j++)if(g_ram[j]!=r[j]){
    raw++;
    if(Scratch(j))continue;
    if(out++<20)fprintf(stderr,"frame %u WRAM %05x %02x %02x\n",frame,j,g_ram[j],r[j]);
  }
  if(out)abort();
  assert(!memcmp(s->cart->ram,g_zenv.sram,0x4000));
  if(vram)assert(!memcmp(s->ppu->vram,g_zenv.vram,sizeof(s->ppu->vram)));
  assert(!memcmp(s->ppu->cgram,g_zenv.ppu->cgram,sizeof(s->ppu->cgram)));
  assert(!memcmp(s->ppu->oam,g_zenv.ppu->oam,sizeof(s->ppu->oam)));
  assert(s->ppu->forcedBlank==g_zenv.ppu->forcedBlank&&s->ppu->brightness==g_zenv.ppu->brightness);
  assert(!g_zenv.ast_reference_seeded);
}
int main(int argc,char **argv) {
  assert(argc==8);size_t os,ss,rs,as;uint8 *o=ReadWholeFile(argv[1],&os),*s=ReadWholeFile(argv[2],&ss),*r=ReadWholeFile(argv[3],&rs),*a=ReadWholeFile(argv[4],&as);
  unsigned w=atoi(argv[5]),id=atoi(argv[6]),avatar=atoi(argv[7]);assert(w>=1&&w<=4&&id>=1&&id<=7&&avatar<=1&&rs==0x400000);
  // Reference restoration: genuine reset, absent modem, actual IPL upload.
  uint8 rr[0x20000];Snes *rest=snes_init(rr);cart_load(rest->cart,1,r,rs,0x4000);rest->astReference=true;snes_reset(rest,true);
  audio_bus=true;port_writes=0;unsigned n=RunUntil(rest,0x808088);audio_bus=false;
  CheckPlatform(rr,w);assert(n==763317&&port_writes==108125);snes_free(rest);free(r);
  // Original reference with the independently selected offline platform inputs
  // at the first clock-service boundary, before any startup frame. This is
  // a host-service override, not an unmodified-original reset claim.
  uint8 ref[0x20000];Snes *sn=snes_init(ref);original_map=true;cart_load(sn->cart,1,o,os,0x4000);sn->astReference=true;snes_reset(sn,true);
  sn->cart->ram[0x2416]=id;sn->cart->ram[0x1c]=avatar;PreparePlatformSpc(sn,o,os);minsp=0x1ff;
  assert(ZeldaInstallAssetPack(a,as));assert(AstAuthenticateBaseAssets(a,as));
  assert(ZeldaAstBeginOriginalBoot(o,os,s,ss,w)==kAstBootNeedsBsxDetection);
  assert(ZeldaAstBootSetPersistentInput(NULL,0,id,avatar)==kAstBootNeedsBsxDetection);
  assert(ZeldaAstContinueOriginalBoot(kAstBootModemOffline)==kAstBootNeedsFirstNmi);
  RunUntil(sn,0x80804d);assert(ref[0x1ffec]==1&&ref[0x1fff9]==0x12&&ref[0x1ffff]==5);
  ref[0x1fff9]=w;ref[0x1ffff]=6;WORD(ref[0x1fff2])=0x5555;WORD(ref[0x1fffa])=0x0e1a;
  RunUntil(sn,0x808088);CheckPlatform(ref,w);CheckPlatform(g_ram,w);CheckMem(sn,true,0);
  unsigned bootsteps=0;
  while(ZeldaAstBootGetPhase()!=kAstBootNeedsWorldAudio){
    AstBootResult before=ZeldaAstBootGetPhase();assert(++bootsteps<=32);
    bool is_nmi = !nmi_boolean;
    assert(ZeldaAstBootAdvance(before,0)!=kAstBootInvalidPhase);
    if(is_nmi){sn->cpu->nmiWanted=true;sn->portAutoRead[0]=0;}
    if(before==kAstBootNeedsWorldMain){supplement=s;RunUntil(sn,0x828392);}
    else RunUntil(sn,0x808088);
  }
  CheckMem(sn,true,0);
  assert(ZeldaAstBootAdvance(kAstBootNeedsWorldAudio,0)==kAstBootNeedsLandingNmi);
  audio_bus=true;port_writes=0;RunUntil(sn,0x808088);audio_bus=false;CheckMem(sn,true,0);
  assert(flag_which_music_type==1 && port_writes==25511);
  AstDungeonSpcBank bank;
  assert(SpcPlayer_ExtractAstDungeonBank(o,os,&bank));
  for(const uint8 *b=bank.stream;b[0]||b[1];){
    unsigned len=b[0]|b[1]<<8,dest=b[2]|b[3]<<8;
    assert(!memcmp(sn->apu->ram+dest,b+4,len));
    assert(!memcmp(g_zenv.player->ram+dest,b+4,len));
    b+=4+len;
  }
  printf("boot,%u,%u,%u,%u,%u,%04x,%02x\n",w,id,avatar,bootsteps,port_writes,dungeon_room_index,g_ram[0x1ffff]);fflush(stdout);
  unsigned frames=0,free_frames=0,move_frames=0,follower_updates=0;bool moved=false;
  static const unsigned week4_messages[]={0x127,0x41,0x128,0x129,0x12a,0x12c};
  unsigned message_count=0, last_message=0;
  for(;frames<2400;frames++){
    // Select ordinary controller inputs at UI operations; no later state write.
    bool message=main_module_index==0x0a;
    if(w==4 && message && dialogue_message_index!=last_message){
      assert(message_count<6 && dialogue_message_index==week4_messages[message_count++]);
      last_message=dialogue_message_index;
    }
    static const unsigned final[]={0xaa,0x83,0xf4,0};
    bool free_control=main_module_index==3&&!submodule_index&&link_player_handler_state==0&&!flag_is_link_immobilized&&!player_sleep_in_bed_state&&!link_pose_for_item&&!messaging_module&&(w==4 ? (g_ram[0xf404]&0x80) && g_ram[0xf3ce]==1 : dialogue_message_index==final[w-1]);
    uint16 input=message&&frames%(w==4?8:2)==0?0x0100:free_control?(w==1?0x0040:w==2?0x0020:w==3?0x0080:link_x_coord>0x1cf9?0x0040:link_x_coord<0x1cf7?0x0080:0x0020):0;
    uint16 prev_x=link_x_coord,prev_y=link_y_coord;
    if(free_control)free_frames++;
    if(free_frames==(w==4?33:23))break;
    unsigned previous_follower_index=tagalong_var2;
    unsigned rev=0;for(unsigned b=0;b<16;b++)rev=rev*2+((input>>b)&1);
    targets[0]=animated_tile_vram_addr;targets[1]=0x40b0;targets[2]=0x41b0;
    sources[0]=animated_tile_data_src;sources[1]=dma_source_addr_9;sources[2]=dma_source_addr_14;
    retained=captured=0;
    for(unsigned k=0;k<3;k++)if(!sources[k]){
      retained|=1u<<k;memcpy(native_words[k],g_ram,lengths[k]);
    }
    assert(ZeldaAstBootAdvance(kAstBootNeedsLandingNmi,input)==kAstBootNeedsOpeningMain);
    sn->portAutoRead[0]=rev;sn->cpu->nmiWanted=true;capture_dma=true;RunUntil(sn,0x808088);capture_dma=false;
    assert(captured==retained);CheckMem(sn,false,frames+1);CheckOpeningVram(sn);
    assert(ZeldaAstBootAdvance(kAstBootNeedsOpeningMain,0)==kAstBootNeedsLandingNmi);
    RunUntil(sn,0x808088);
    CheckMem(sn,false,frames+1);CheckOpeningVram(sn);
    if(free_control && (prev_x!=link_x_coord||prev_y!=link_y_coord)){moved=true;move_frames++;}
    if(free_control&&previous_follower_index!=tagalong_var2)follower_updates++;
    if(frames%50==0)fprintf(stderr,"week %u frame %u mod %02x/%02x player %02x sleep %u text %02x/%02x/%04x xy %04x,%04x\n",w,frames,main_module_index,submodule_index,link_player_handler_state,player_sleep_in_bed_state,messaging_module,text_render_state,dialogue_message_index,link_x_coord,link_y_coord);
  }
  CheckMem(sn,true,frames);
  if(w!=4)assert(free_frames==23&&moved&&frames<1200);
  else assert(free_frames==33&&moved&&follower_updates&&frames<2400&&main_module_index==3&&!submodule_index&&!link_player_handler_state&&g_ram[0xf3ce]==1&&g_ram[0xf3c8]&&message_count==6);
  assert(AstSaveValidate(g_zenv.sram,g_zenv.sram_size)==kAstSaveOk);
  printf("control,%u,%u,%u,%u,%u,%u\n",w,id,avatar,move_frames,follower_updates,message_count);
  printf("opening,%u,%u,%u,%u,%u,%u,%02x,%02x,%02x,%02x,%04x,%04x,%04x,%u\n",w,id,avatar,frames,free_frames?free_frames-1:0,moved,main_module_index,submodule_index,link_player_handler_state,player_sleep_in_bed_state,dialogue_message_index,link_x_coord,link_y_coord,max_vram_diffs);
  snes_free(sn);return 0;
}
