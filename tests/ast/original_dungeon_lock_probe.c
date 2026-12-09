#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"
#include "src/ancilla.h"
#include "snes/dma.h"
static unsigned long long instructions;
static unsigned RunBank(Snes *sn, unsigned bank, unsigned db, unsigned pc, unsigned x, bool rtl) {
  Cpu *c=sn->cpu;c->k=bank;c->db=db;c->pc=pc;c->dp=0;c->e=false;c->sp=rtl?0x1fc:0x1fd;
  cpu_setFlags(c,0x30);c->a=pc==0x8348?ancilla_type[x]:0;c->y=0;c->x=x;
  WORD(sn->ram[c->sp+1])=0x7fff;if(rtl)sn->ram[0x1ff]=bank;
  unsigned steps=0,minsp=c->sp;
  while(c->k!=bank||c->pc!=0x8000||c->sp!=0x1ff){assert(++steps<100000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
  instructions+=steps;return minsp;
}
static unsigned RunReturn(Snes *sn,unsigned pc){return RunBank(sn,0x81,0x80,pc,0,true);}
static bool Equal(Snes *sn,unsigned sp){
  unsigned diffs=0;
  for(unsigned i=16;i<0x20000;i++)if(!(i>sp&&i<=0x1ff)&&g_ram[i]!=sn->ram[i]){if(diffs++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]);}
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
  return !diffs;
}
int main(int argc,char **argv){
  assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&rs==0x100000&&ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);
  unsigned cases=0,opened=0,denied=0,frames=0;
  for(unsigned dir=0;dir<4;dir++)for(unsigned slot=0;slot<8;slot++)for(unsigned palace=0;palace<16;palace++)for(unsigned variant=0;variant<8;variant++){
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof(ref));memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    player_is_indoors=1;main_module_index=3;cur_palace_index_x2=palace*2;
    link_direction_facing=dir*2;link_y_coord=0x1280;link_x_coord=0x1280;
    link_is_on_lower_level=!!(variant&2);flag_is_link_immobilized=!!(variant&4);
    WORD(g_ram[0xf368])=(variant&1)?0x8000>>palace:0;
    link_bigkey=(variant&1)?0:0xffff;
    int x=link_x_coord+(int[]){0,0,-1,17}[dir],y=link_y_coord+(int[]){7,24,8,8}[dir];
    unsigned pos=((y&0x1f8)<<3)|((x&0x1f8)>>3)|(link_is_on_lower_level?0x1000:0);
    dung_bg2_attr_table[pos]=0xf0|slot;
    dung_door_direction[slot]=dir;door_type_and_slot[slot]=0x1e;dung_door_tilemap_address[slot]=(uint16[]){0x210,0x1810,0x408,0x478}[dir];
    memcpy(ref,g_ram,sizeof(ref));unsigned sp=RunReturn(sn,0xcf46);Dungeon_ProcessTorchesAndDoors();
    if(!Equal(sn,sp)){fprintf(stderr,"contact week=%u dir=%u slot=%u palace=%u variant=%u\n",week,dir,slot,palace,variant);return 1;}
    cases++;
    if(!flag_is_link_immobilized){if(variant&1){assert(submodule_index==4);opened++;}else{assert(main_module_index==0xa && dialogue_message_index==0x74);denied++;}}
    if(submodule_index==4){
      for(unsigned f=0;f<16;f++){
        unsigned next_sp=RunReturn(sn,0xd54a);if(next_sp<sp)sp=next_sp;Module07_04_UnlockDoor();
        if(!Equal(sn,sp)){fprintf(stderr,"unlock week=%u dir=%u slot=%u palace=%u variant=%u f=%u\n",week,dir,slot,palace,variant,f);return 1;}
        frames++;
      }
      assert(!submodule_index && (dung_door_opened & (0x8000>>slot)));
    }
  }
  unsigned scans=0,cracks=0,debris=0,retired=0;
  for(unsigned dir=0;dir<4;dir++)for(unsigned slot=0;slot<8;slot++)for(unsigned variant=0;variant<4;variant++)for(unsigned cell=0;cell<9;cell++)for(unsigned bomb=0;bomb<2;bomb++){
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof(ref));memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    player_is_indoors=1;main_module_index=3;
    unsigned x=0x1280,y=0x1280,pos=((y&0x1f8)<<3|(x&0x1f8)>>3)-0x82+(cell/3)*128+(cell%3)*2;
    dung_bg2_attr_table[pos]=0xf0|slot;
    dung_door_direction[slot]=dir;door_type_and_slot[slot]=(uint16[]){0x28,0x2a,0x2e,0x1c}[variant];dung_door_tilemap_address[slot]=(uint16[]){0x210,0x1810,0x408,0x478}[dir];
    dung_loade_bgoffs_h_copy=0x1200;dung_loade_bgoffs_v_copy=0x1200;
    WORD(g_ram[0])=y;WORD(g_ram[2])=x;g_ram[0xe]=bomb;
    memcpy(ref,g_ram,sizeof(ref));unsigned sp=RunBank(sn,0x81,0x88,0xd2c8,0,true);Bomb_CheckForDestructibles(x,y,bomb);
    if(!Equal(sn,sp)){fprintf(stderr,"blast week=%u dir=%u slot=%u variant=%u cell=%u bomb=%u\n",week,dir,slot,variant,cell,bomb);return 1;}scans++;
    assert((submodule_index==9)==(variant!=3));
    if(submodule_index==9){
      unsigned p=RunReturn(sn,0xd53d);if(p<sp)sp=p;Module07_09_OpenCrackedDoor();
      if(!Equal(sn,sp)){fprintf(stderr,"crack week=%u dir=%u slot=%u variant=%u cell=%u bomb=%u\n",week,dir,slot,variant,cell,bomb);return 1;}cracks++;
      assert(!submodule_index && (dung_door_opened&(0x8000>>slot)));
    }
  }
  for(unsigned dir=0;dir<4;dir++)for(unsigned bomb=0;bomb<2;bomb++)for(unsigned variant=0;variant<32;variant++){
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof(ref));memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    main_module_index=3;player_is_indoors=1;ancilla_type[bomb]=8;
    WORD(g_ram[0x3b6+2*bomb])=0x1200+(int[]){0,8,16,128,236,240,250,256}[variant&7];
    WORD(g_ram[0x3ba+2*bomb])=0x1200+(int[]){0,8,16,128,236,240,250,256}[7-(variant&7)];
    g_ram[0x3be + bomb]=dir;g_ram[0x3c0+bomb]=7;g_ram[0x3c2+bomb]=0;
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200;oam_priority_value=(variant&8)?0x1000:0x2000;sort_sprites_setting=!!(variant&16);
    memcpy(ref,g_ram,sizeof(ref));unsigned sp=0x1ff;
    for(unsigned f=0;f<32;f++){
      oam_cur_ptr=WORD(ref[0x90])=0x830;oam_ext_cur_ptr=WORD(ref[0x92])=0xa2c;
      unsigned p=RunBank(sn,0x88,0x88,0xa0ad,bomb,false);if(p<sp)sp=p;Ancilla08_DoorDebris(bomb);
      if(!Equal(sn,sp)){fprintf(stderr,"debris week=%u dir=%u bomb=%u variant=%u f=%u\n",week,dir,bomb,variant,f);return 1;}debris++;
    }
    assert(!ancilla_type[bomb]);retired++;
  }
  unsigned chains=0,chain_ticks=0;
  for(unsigned dir=0;dir<4;dir++)for(unsigned bomb=0;bomb<2;bomb++){
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof(ref));memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    player_is_indoors=1;main_module_index=3;unsigned slot=0;
    unsigned x=0x1280,y=0x1280,pos=((y&0x1f8)<<3|(x&0x1f8)>>3)-0x82;
    dung_bg2_attr_table[pos]=0xf0|slot;door_type_and_slot[slot]=0x2e;dung_door_direction[slot]=dir;dung_door_tilemap_address[slot]=(uint16[]){0x210,0x1810,0x408,0x478}[dir];
    dung_loade_bgoffs_h_copy=0x1200;dung_loade_bgoffs_v_copy=0x1200;
    BG2HOFS_copy=BG2HOFS_copy2=BG2VOFS_copy=BG2VOFS_copy2=0x1200;
    ancilla_type[bomb]=7;ancilla_numspr[bomb]=0x18;ancilla_arr3[bomb]=160;ancilla_timer[bomb]=8;ancilla_dir[bomb]=dir;
    ancilla_x_lo[bomb]=x;ancilla_x_hi[bomb]=x>>8;ancilla_y_lo[bomb]=y;ancilla_y_hi[bomb]=y>>8;
    g_ram[0x3c0+bomb]=7;link_x_coord=link_y_coord=0x1200;link_z_coord=0xffff;
    memcpy(ref,g_ram,sizeof(ref));unsigned sp=0x1ff,blast=0,transition=0;
    for(unsigned f=0;ancilla_type[bomb]&&f<300;f++){
      oam_cur_ptr=WORD(ref[0x90])=0x830;oam_ext_cur_ptr=WORD(ref[0x92])=0xa2c;
      frame_counter=ref[0x1a]=f;unsigned p;
      if(submodule_index==9){p=RunReturn(sn,0xd53d);Module07_09_OpenCrackedDoor();transition++;if(p<sp)sp=p;if(!Equal(sn,sp)){fprintf(stderr,"chain crack f=%u\n",f);return 1;}}
      unsigned type=ancilla_type[bomb];assert(type==7||type==8);
      Oam_ResetRegionBases();const uint16 bases[]={0x30,0x1d0,0,0x30,0x120,0x140};memcpy(ref+0xfe0,bases,sizeof(bases));
      cur_object_index=ref[0xfa0]=bomb;
      p=RunBank(sn,0x88,0x88,0x8348,bomb,false);Ancilla_ExecuteOne(type,bomb);
      if(p<sp)sp=p;if(!Equal(sn,sp)){fprintf(stderr,"chain week=%u dir=%u bomb=%u f=%u type=%u phase=%u\n",week,dir,bomb,f,type,ancilla_item_to_link[bomb]);return 1;}
      blast+=type==8;chain_ticks++;
    }
    assert(!ancilla_type[bomb]&&transition==1&&blast==32&&(dung_door_opened&0x8000));chains++;
  }
  printf("chains=%u chain_ticks=%u\n",chains,chain_ticks);
  printf("scans=%u cracks=%u debris=%u retired=%u\n",scans,cracks,debris,retired);
  printf("week=%u contacts=%u opened=%u denied=%u unlock_ticks=%u instructions=%llu\n",week,cases,opened,denied,frames,instructions);snes_free(sn);return 0;
}
