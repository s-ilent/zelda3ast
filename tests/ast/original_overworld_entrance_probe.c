#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/overworld.h"
#include "src/nmi.h"
#include "src/load_gfx.h"
#include "snes/dma.h"

static bool Compare(Snes *sn, const uint8 *ref_ram, unsigned minsp,
                    unsigned week, unsigned sc, unsigned f,
                    const char *stage, unsigned steps) {
  unsigned diff = 0;
  for (unsigned i = 0; i < 0x20000; i++) if (g_ram[i] != ref_ram[i]) {
    // Same direct-page/stack exclusions as AST83; no movement/OAM exceptions.
    if (i < 16 || (i >= 0xbd && i <= 0xcd) || (i > minsp && i <= 0x1ff)) continue;
    if (++diff <= 20) fprintf(stderr, "%s WRAM %05x %02x %02x\n", stage, i, g_ram[i], ref_ram[i]);
  }
  unsigned sr = memcmp(g_zenv.sram, sn->cart->ram, 0x4000) != 0;
  unsigned v = memcmp(g_zenv.ppu->vram, sn->ppu->vram, sizeof(sn->ppu->vram)) != 0;
  unsigned cg = memcmp(g_zenv.ppu->cgram, sn->ppu->cgram, sizeof(sn->ppu->cgram)) != 0;
  unsigned oa = memcmp(g_zenv.ppu->oam, sn->ppu->oam, sizeof(sn->ppu->oam)) != 0;
  printf("%u,%u,%s,%u,%u,%u,%u,%u,%u,%u\n", week, sc, stage, f, steps, diff, sr, v, cg, oa);
  fflush(stdout);
  return !(diff || sr || v || cg || oa);
}

#include "src/sprite.h"
#include "src/sprite_main.h"

static unsigned WordAt(const uint8 *rom, unsigned address) {
  unsigned offset = ((address >> 16) & 127) * 0x8000 + (address & 0x7fff);
  return rom[offset] | rom[offset+1] << 8;
}
static unsigned RunReturn(Snes *sn, unsigned bank, unsigned entry, bool long_return,
                          unsigned flags, unsigned x, unsigned y, unsigned *minsp) {
  Cpu *c=sn->cpu;
  c->k=c->db=bank; c->pc=entry; c->dp=0; c->e=false;
  c->sp=long_return?0x1fc:0x1fd; cpu_setFlags(c,flags);
  c->a=0; c->x=x; c->y=y;
  WORD(sn->ram[c->sp+1])=0x7fff;
  if(long_return) sn->ram[0x1ff]=bank;
  if(c->sp<*minsp)*minsp=c->sp;
  unsigned steps=0;
  while(c->k!=bank || c->pc!=0x8000 || c->sp!=0x1ff) {
    assert(++steps<200000); cpu_runOpcode(c);
    while(sn->dma->dmaBusy) dma_doDma(sn->dma);
    if(c->sp<*minsp)*minsp=c->sp;
  }
  return steps;
}
static void Clear(Snes *sn) {
  snes_reset(sn,true); ppu_reset(g_zenv.ppu);
  memset(g_ram,0,0x20000);
  memset(g_zenv.sram,0,0x4000); memset(sn->cart->ram,0,0x4000);
  ZeldaSetMainModule(9);
}
// Original full entrance activation and door-animation caller tests.
static void SetEntrancePosition(unsigned pos) {
  overworld_offset_base_x=0x80;overworld_offset_base_y=0x400;
  overworld_offset_mask_x=0x7e;overworld_offset_mask_y=0x3f0;
  link_x_coord=(overworld_offset_base_x+(pos&0x7e))*8;
  link_y_coord=overworld_offset_base_y+(pos>>7)*16-7;
}
// Original NMI stripe-command consumer, stopping before the next NMI task.
static unsigned Upload(Snes *sn,unsigned *minsp) {
  Cpu *c=sn->cpu;
  c->k=c->db=0x80;c->pc=0x8d91;c->dp=0;c->e=false;c->sp=0x1ff;
  cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
  unsigned steps=0;
  while(c->k!=0x80 || c->pc!=0x8db5 || c->sp!=0x1ff) {
    assert(++steps<100000);cpu_runOpcode(c);
    while(sn->dma->dmaBusy)dma_doDma(sn->dma);
    if(c->sp<*minsp)*minsp=c->sp;
  }
  HandleStripes14(g_ram+0x1002);
  vram_upload_offset=0;nmi_load_bg_from_vram=0;
  return steps;
}
int main(int argc,char **argv) {
  assert(argc==4);
  unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);
  size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  puts("week,screen,stage,fixture,steps,wram_outside_scratch,sram,vram,cgram,oam");
  const uint16 *map8=GetMap16toMap8Table();
  unsigned good=0;
  while(good<4096&&!LookupInOwEntranceTab(map8[good*4+2]&511,map8[good*4+3]&511))good++;
  assert(good<4096);
  // Every original destination record, all follower identities, both
  // dropped states, and representative pose/handler/progress/message states.
  for(unsigned i=0;i<87;i++)for(unsigned f=0;f<256;f++) {
    Clear(sn);unsigned area=WordAt(rom,0x9bb4d8+2*i),pos=WordAt(rom,0x9bb586+2*i);
    overworld_area_index=overworld_screen_index=area;SetEntrancePosition(pos);
    link_direction_facing=2;dung_bg2[pos>>1]=good;
    WORD(g_ram[0x2b2])=(week-1)*2;
    g_ram[0xf3ce]=f&15;g_ram[0xf3d5]=(f&16)?128:0;
    link_pose_for_item=(f&32)?1:0;big_key_door_message_triggered=(f&64)?1:0;
    g_ram[0xf37c]=(f&128)?0:0x7f;link_player_handler_state=(f&64)?2:0;
    link_auxiliary_state=3;link_incapacitated_timer=7;which_entrance=0x5c;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp=0x1ff;
    unsigned steps=RunReturn(sn,0x9b,0xb693,true,0x30,0,0,&minsp);
    Overworld_UseEntrance();
    if(!Compare(sn,ref_ram,minsp,week,i,f,"activate",steps))return 1;
  }
  unsigned terrain_activations=0;
  // Independently construct original terrain for every usable entrance
  // record, then test its real tile pattern in all four facing directions.
  for(unsigned i=0;i<87;i++) {
    unsigned area=WordAt(rom,0x9bb4d8+2*i),pos=WordAt(rom,0x9bb586+2*i);
    if(area>=56 || (area&7)==7)continue;
    for(unsigned f=0;f<4;f++) {
      Clear(sn);overworld_screen_index=overworld_area_index=area;
      Overworld_LoadGFXAndScreenSize();
      if((pos&0x7e)>overworld_offset_mask_x || ((pos>>7)*16)>overworld_offset_mask_y)continue;
      link_x_coord=(overworld_offset_base_x+(pos&0x7e))*8;
      link_y_coord=overworld_offset_base_y+(pos>>7)*16-7;
      link_direction_facing=f*2;WORD(g_ram[0x2b2])=(week-1)*2;
      memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp=0x1ff;
      unsigned steps=RunReturn(sn,0x82,0xe9a1,false,0,0,0,&minsp);
      Overworld_DecompressAndDrawAllQuadrants();
      if(!Compare(sn,ref_ram,minsp,week,i,f,"terrain",steps))return 1;
      steps=RunReturn(sn,0x9b,0xb693,true,0x30,0,0,&minsp);
      Overworld_UseEntrance();
      if(!Compare(sn,ref_ram,minsp,week,i,f,"terrain_entrance",steps))return 1;
      terrain_activations += ZeldaGetMainModule()==15;
      if(nmi_load_bg_from_vram==1){
        steps=Upload(sn,&minsp);
        if(!Compare(sn,ref_ram,minsp,week,i,f,"terrain_upload",steps))return 1;
      }
    }
  }
  fprintf(stderr,"TERRAIN_ACTIVATIONS,%u,%u\n",week,terrain_activations);
  // Find actual tile definitions for both halves of small and large doors.
  const unsigned patterns[]={0xe9,0x149,0x169};
  for(unsigned d=0;d<3;d++)for(unsigned side=0;side<2;side++) {
    unsigned tile=0;
    while(tile<4096&&(map8[tile*4+(side?0:1)]&0x41ff)!=(patterns[d]|(side?0x4000:0)))tile++;
    assert(tile<4096);
    for(unsigned f=0;f<16;f++) {
      Clear(sn);unsigned pos=0x410+(f&3)*0x82;
      SetEntrancePosition(pos);overworld_screen_index=overworld_area_index=0x1e;
      link_direction_facing=0;g_ram[0xf3c7]=f>>2;WORD(g_ram[0x2b2])=(week-1)*2;
      dung_bg2[(pos>>1)+side]=tile;
      memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp=0x1ff;
      unsigned steps=RunReturn(sn,0x9b,0xb693,true,0x30,0,0,&minsp);
      Overworld_UseEntrance();
      if(!Compare(sn,ref_ram,minsp,week,d,side*16+f,"door",steps))return 1;
      if(nmi_load_bg_from_vram==1) {
        steps=Upload(sn,&minsp);
        if(!Compare(sn,ref_ram,minsp,week,d,side*16+f,"door_upload",steps))return 1;
      }
      if(submodule_index==12) {
        unsigned n=0;
        while(submodule_index==12) {
          assert(n<40);
          steps=RunReturn(sn,0x82,0xabae,false,0x30,0,0,&minsp);
          Module09_0C_OpenBigDoor();
          if(!Compare(sn,ref_ram,minsp,week,d,(side*16+f)*40+n,"animation",steps))return 1;
          if(nmi_load_bg_from_vram==1) {
            steps=Upload(sn,&minsp);
            if(!Compare(sn,ref_ram,minsp,week,d,(side*16+f)*40+n,"animation_upload",steps))return 1;
          }
          n++;
        }
      }
    }
  }
  snes_free(sn);return 0;
}
