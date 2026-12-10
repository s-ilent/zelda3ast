#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"
#include "src/player.h"
static const uint8 *supplement;
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
void __real_cart_write(Cart *, uint8_t, uint16_t, uint8_t);
void __wrap_cart_write(Cart *c,uint8_t bank,uint16_t addr,uint8_t value) { __real_cart_write(c,bank,addr,value); }
uint8_t __wrap_cart_read(Cart *c, uint8_t bank, uint16_t addr) {
  if (bank >= 0x4a && bank <= 0x4f && addr >= 0x8000)
    return supplement[(bank - 0x20)*0x8000u + (addr & 0x7fff)];
  return __real_cart_read(c,bank,addr);
}
static void RunTo(Snes *sn, unsigned start, unsigned end, uint8 db, uint8 flags, unsigned sp) {
  Cpu *c=sn->cpu;
  c->k=start>>16;c->pc=start;c->db=db;c->dp=0;c->e=false;c->sp=sp;
  cpu_setFlags(c,flags);c->a=c->x=c->y=0;
  unsigned steps=0;
  while(c->k!=(end>>16)||c->pc!=(uint16)end||c->sp!=0x1ff) {
    assert(++steps<1000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);
  }
}
static unsigned Call(Snes *sn,unsigned *low) {
  Cpu *c=sn->cpu;c->k=0x81;c->db=0;c->pc=0xc3ba;c->dp=0;c->e=false;c->sp=0x1fc;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
  sn->ram[0x1fd]=0xff;sn->ram[0x1fe]=0x7f;sn->ram[0x1ff]=0x81;
  unsigned steps=0;if(c->sp<*low)*low=c->sp;
  while(c->k!=0x81||c->pc!=0x8000||c->sp!=0x1ff){assert(++steps<100000);cpu_runOpcode(c);if(c->sp<*low)*low=c->sp;}
  return steps;
}
static unsigned CallPlate(Snes *sn,unsigned *low) {
  Cpu *c=sn->cpu;c->k=0x82;c->db=0;c->pc=0x982a;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
  unsigned steps=0;if(c->sp<*low)*low=c->sp;
  while(!(c->sp==0x1ff&&c->k==0x82&&snes_read(sn,(c->k<<16)|c->pc)==0x60)){assert(++steps<100000);cpu_runOpcode(c);if(c->sp<*low)*low=c->sp;}
  return steps;
}
static bool Compare(Snes *sn,unsigned low) {
  unsigned n=0;for(unsigned i=16;i<0x20000;i++) {
    if((i>=0xbd&&i<=0xcd)||(i>=0x7c&&i<=0x7f)||(i>=0xb7&&i<=0xb9)||(i>low&&i<0x200))continue;
    if(g_ram[i]!=sn->ram[i]) {if(n++<30)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]);}
  }
  unsigned v=memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))!=0;
  unsigned c=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0;
  unsigned o=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
  unsigned s=memcmp(g_zenv.sram,sn->cart->ram,0x4000)!=0;
  if(n||v||c||o||s)fprintf(stderr,"DIFF wram=%u vram=%u cgram=%u oam=%u sram=%u\n",n,v,c,o,s);
  return !(n||v||c||o||s);
}
// Independently load actual original room geometry, then vary the input state
// to the original tag dispatcher (without copying reference results).
int main(int argc,char **argv) {
  assert(argc==5);size_t rs,as,fs;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]);assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));
  supplement=ReadWholeFile(argv[4],&fs);assert(ZeldaConfigureAstDungeonFloors(supplement,fs));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  static uint8 native_room[0x20000],reference_room[0x20000];
  unsigned counts[3]={0},reveals=0,shutter_changes=0,cases=0,empty=0,plates=0,plate_attempts=0,plate_calls=0,boss_rooms=0,boss_cases=0,boss_open=0;unsigned long long steps=0;
  for(unsigned room=0;room<144;room++) {
    const uint8 *hdr=GetRoomHeaderPtr(room);
    for(unsigned slot=0;slot<2;slot++) {
      unsigned tag=hdr[5+slot];if(tag!=0x15&&tag!=0x17&&(tag<0x40||tag>0x42))continue;
      snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof ref_ram);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
      dungeon_room_index=dungeon_room_index_prev=dungeon_room_index2=room;player_is_indoors=1;main_module_index=3;
      WORD(g_ram[0x2b2])=(week-1)*2;
      static const unsigned operands[]={0xd16c,0xd173,0xd17a,0xd181,0xd188,0xd18f,0xd196};
      for(unsigned i=0;i<7;i++){const uint8 *op=rom+0x10000+(operands[i]&0x7fff);unsigned a=op[0]|op[1]<<8|op[2]<<16;memcpy(g_ram+0xf940+i*128,rom+((a>>16)&31)*0x8000+(a&0x7fff),128);}
      memcpy(attributes_for_tile,rom+0x728ed,0x140);memcpy(attributes_for_tile+0x1c0,rom+0x728ed+0x140,0x40);
      memcpy(ref_ram,g_ram,sizeof ref_ram);
      RunTo(sn,0x82c1b9,0x82c1ef,0,0x34,0x1ff);RunTo(sn,0x8eafa8,0x8eafd6,0,0x34,0x1ff);RunTo(sn,0x81b962,0x81b985,0,0x34,0x1ff);
      Dungeon_LoadAndDrawRoom();Dungeon_LoadCustomTileAttr();Dungeon_LoadAttributeTable();
      assert(dung_hdr_tag[slot]==tag && ref_ram[0xae + slot]==tag);
      if(tag==0x15) {
        boss_rooms++;
        memcpy(native_room,g_ram,sizeof native_room);memcpy(reference_room,ref_ram,sizeof reference_room);
        // All actual boss shutter placements, vary palette-independent prize
        // flags including the unrelated ALTTP bytes and prior door state.
        for(unsigned palace=0;palace<9;palace++)for(unsigned bits=0;bits<256;bits+=17)for(unsigned down=0;down<2;down++) {
          memcpy(g_ram,native_room,sizeof native_room);memcpy(ref_ram,reference_room,sizeof reference_room);
          memset(g_ram,0,16);memset(ref_ram,0,16);memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
          dung_hdr_tag[slot^1]=ref_ram[0xae + (slot^1)]=0;
          cur_palace_index_x2=WORD(ref_ram[0x40c])=palace*2;
          g_ram[0xf37c]=ref_ram[0xf37c]=bits;
          dung_flag_trapdoors_down=WORD(ref_ram[0x468])=down;
          dung_cur_door_pos=WORD(ref_ram[0x68e])=6;
          door_animation_step_indicator=WORD(ref_ram[0x690])=2;
          unsigned low=0x1ff;steps+=Call(sn,&low);Dungeon_HandleRoomTags();boss_cases++;
          if(!Compare(sn,low)){fprintf(stderr,"boss shutter week=%u room=%02x palace=%u bits=%02x down=%u\n",week,room,palace,bits,down);return 1;}
          boss_open+=dung_hdr_tag[slot]==0;
        }
        continue;
      }
      if(tag==0x17) {
        memcpy(native_room,g_ram,sizeof native_room);memcpy(reference_room,ref_ram,sizeof reference_room);
        // Locate the actual 2x2 pressure plates in the original attribute map.
        for(unsigned pos=0;pos<0x2000-65;pos++) {
          if((pos&63)==63)continue;
          unsigned attr=native_room[0x12000+pos];
          if((attr!=0x23&&attr!=0x24)||WORD(native_room[0x12000+pos])!=attr*0x101||WORD(native_room[0x12040+pos])!=attr*0x101)continue;
          assert(WORD(reference_room[0x12000+pos])==attr*0x101&&WORD(reference_room[0x12040+pos])==attr*0x101);
          plates++;
          for(unsigned down=0;down<2;down++)for(unsigned latched=0;latched<2;latched++)for(unsigned immobile=0;immobile<2;immobile++)for(unsigned aux=0;aux<2;aux++) {
            memcpy(g_ram,native_room,sizeof native_room);memcpy(ref_ram,reference_room,sizeof reference_room);
            memset(g_ram,0,16);memset(ref_ram,0,16);memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
            dung_hdr_tag[slot^1]=ref_ram[0xae + (slot^1)]=0;
#define SET(v,val) do { (v)=(val);memcpy(ref_ram+((uint8*)&(v)-g_ram),&(v),sizeof(v)); } while(0)
            SET(link_x_coord,(room&15)*512+(pos&63)*8+1);SET(link_y_coord,(room>>4)*512+((pos>>6)&63)*8-14);
            SET(link_is_on_lower_level,pos>=0x1000);SET(dung_flag_trapdoors_down,down);SET(dung_door_switch_triggered,latched);SET(flag_is_link_immobilized,immobile);SET(link_auxiliary_state,aux);SET(vram_upload_offset,0);
            unsigned low=0x1ff;steps+=Call(sn,&low);Dungeon_HandleRoomTags();plate_attempts++;
            if(!Compare(sn,low)){fprintf(stderr,"plate trigger week=%u room=%02x pos=%04x attr=%02x down=%u latched=%u immobilized=%u aux=%u\n",week,room,pos,attr,down,latched,immobile,aux);return 1;}
            if(!latched&&!immobile&&!aux)assert(submodule_index==(attr==0x24?23:5));
            if(submodule_index==23) {
              unsigned ticks=0;
              while(submodule_index==23){assert(++ticks<=32);steps+=CallPlate(sn,&low);Module07_17_PressurePlate();plate_calls++;
                if(!Compare(sn,low)){fprintf(stderr,"plate lifecycle week=%u room=%02x pos=%04x tick=%u\n",week,room,pos,ticks);return 1;}}
              assert(ticks==32&&submodule_index==5&&link_y_coord==(room>>4)*512+((pos>>6)&63)*8-14);
            }
#undef SET
          }
        }
        continue;
      }
      assert(dung_num_chests_x2==WORD(ref_ram[0x496]));
      bool no_chest=tag!=0x40&&!dung_num_chests_x2;
      if(no_chest){assert(tag==0x42 && dung_index_of_torches==dung_index_of_torches_start);empty++;}
      if(tag!=0x40)assert(dung_num_chests_x2<=12);
      memcpy(native_room,g_ram,sizeof native_room);memcpy(reference_room,ref_ram,sizeof reference_room);
      counts[tag-0x40]++;
      for(unsigned lit=0;lit<=16;lit++)for(unsigned rotation=0;rotation<16;rotation++)for(unsigned state=0;state<2;state++)for(unsigned down=0;down<2;down++)for(unsigned skip=0;skip<2;skip++) {
        // A zero-chest header cannot enter the original do/while reveal loop
        // safely. Test its non-trigger and skipped states only.
        if(no_chest&&!skip&&((tag==0x41&&state)||(tag==0x42&&lit>=2)))continue;
        memcpy(g_ram,native_room,sizeof native_room);memcpy(ref_ram,reference_room,sizeof reference_room);
        memset(g_ram,0,16);memset(ref_ram,0,16);memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
        // Other tag disabled to isolate this mechanic; preserve actual slot.
        dung_hdr_tag[slot^1]=ref_ram[0xae + (slot^1)]=0;
        for(unsigned i=0;i<16;i++) {
          unsigned high=(((i+rotation)&15)<lit)?0x8000:0;
          dung_object_tilemap_pos[i]=(dung_object_tilemap_pos[i]&0x7fff)|high;
          WORD(ref_ram[0x540+i*2])=(WORD(ref_ram[0x540+i*2])&0x7fff)|high;
        }
        dung_flag_statechange_waterpuzzle=ref_ram[0x642]=state;
        dung_flag_trapdoors_down=WORD(ref_ram[0x468])=down;
        flag_skip_call_tag_routines=ref_ram[0x4c7]=skip;
        unsigned low=0x1ff;steps+=Call(sn,&low);Dungeon_HandleRoomTags();
        if(!Compare(sn,low)){fprintf(stderr,"week=%u room=%02x tag=%02x slot=%u lit=%u rotation=%u state=%u down=%u skip=%u\n",week,room,tag,slot,lit,rotation,state,down,skip);return 1;}
        bool reveal=!skip&&((tag==0x41&&state)||(tag==0x42&&lit>=2));
        bool change=!skip&&tag==0x40&&down!=(lit<2);
        assert((dung_hdr_tag[slot]==0)==reveal);assert((dung_flag_trapdoors_down!=down)==change);
        assert((submodule_index==5)==change);
        if(reveal)assert(nmi_load_bg_from_vram==1&&vram_upload_offset==12*dung_num_chests_x2);
        reveals+=reveal;shutter_changes+=change;cases++;
      }
    }
  }
  printf("week=%u torch_doors=%u switch_chests=%u torch_chests=%u cases=%u reveals=%u shutter_changes=%u empty=%u plates=%u plate_attempts=%u plate_calls=%u boss_rooms=%u boss_cases=%u boss_open=%u steps=%llu\n",week,counts[0],counts[1],counts[2],cases,reveals,shutter_changes,empty,plates,plate_attempts,plate_calls,boss_rooms,boss_cases,boss_open,steps);snes_free(sn);return 0;
}
