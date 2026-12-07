#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"
#include "src/player.h"
#include "src/nmi.h"
static const uint8 *supplement;
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t bank, uint16_t addr) {
  if (bank >= 0x4a && bank <= 0x4f && addr >= 0x8000)
    return supplement[(bank - 0x20)*0x8000u + (addr & 0x7fff)];
  return __real_cart_read(c,bank,addr);
}
static unsigned minsp;
static void RunTo(Snes *sn, unsigned start, unsigned end, uint8 db, uint8 flags, unsigned sp) {
  Cpu *c=sn->cpu;
  c->k=start>>16;c->pc=start;c->db=db;c->dp=0;c->e=false;c->sp=sp;
  cpu_setFlags(c,flags);c->a=c->x=c->y=0;minsp=sp;
  unsigned steps=0;
  while(c->k!=(end>>16)||c->pc!=(uint16)end||c->sp!=0x1ff) {
    assert(++steps<1000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
  }
}
int main(int argc,char **argv) {
  assert(argc==5); unsigned week=atoi(argv[3]); size_t rs,as,fs;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,rs,week,false)); assert(ZeldaConfigureAstCampaign(rom,rs,week));
  supplement=ReadWholeFile(argv[4],&fs);assert(ZeldaConfigureAstDungeonFloors(supplement,fs));
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);
  unsigned init_cases=0, load_cases=0, upload_cases=0, palette_cases=0, scroll_cases=0, scroll_calls=0, attr_calls=0, arrival_cases=0, arrival_calls=0;
  static const int offsets[]={16,-16,1,-1};
  static const uint8 directions[]={8,4,2,1};
  for(unsigned room=0;room<144;room++) for(unsigned d=0;d<4;d++) {
    int prev=(int)room+offsets[d];
    if(prev<0 || prev>=144 || (d>=2 && (prev>>4)!=(room>>4))) continue;
    for(unsigned variant=0;variant<2;variant++) {
      snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);
      memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
      dungeon_room_index=room;dungeon_room_index_prev=dungeon_room_index2=prev;
      player_is_indoors=1;main_module_index=3;submodule_index=2;
      WORD(g_ram[0x2b2])=(week-1)*2;
      link_direction=directions[d]; link_direction_facing=d*2;
      BG2HOFS_copy2=BG1HOFS_copy2=((prev&15)<<9)+128;
      BG2VOFS_copy2=BG1VOFS_copy2=((prev>>4)<<9)+128;
      link_x_coord=BG2HOFS_copy2+128;link_y_coord=BG2VOFS_copy2+128;
      hdr_dungeon_dark_with_lantern=variant;
      dung_num_lit_torches=variant+1;
      sprite_gfx_subset_0=12;sprite_gfx_subset_1=13;sprite_gfx_subset_2=14;sprite_gfx_subset_3=15;
      incremental_counter_for_vram=16;overworld_map_state=5;
      save_dung_info[room]=variant?0x1500:0;
      // Cold versus revisited destination history; cached old-room actors
      // represent ordinary live and paused entries, not injected room data.
      for(unsigned k=0;k<4;k++) dungeon_room_history[k]=0xffff;
      dungeon_room_history[0]=prev;
      if(variant) {
        dungeon_room_history[1]=room;
        sprite_where_in_room[room]=1;
      }
      for(unsigned k=0;k<2;k++) {
        sprite_state[k]=9;sprite_type[k]=0x4f;
        Sprite_SetX(k,link_x_coord+16*k);Sprite_SetY(k,link_y_coord+32);
        sprite_A[k]=k;sprite_D[k]=d;sprite_pause[k]=variant&&k==1;
        sprite_floor[k]=k;sprite_oam_flags[k]=5;sprite_delay_main[k]=12;
      }
      static const unsigned operands[]={0xd16c,0xd173,0xd17a,0xd181,0xd188,0xd18f,0xd196};
      for(unsigned i=0;i<7;i++) {const uint8 *op=rom+0x10000+(operands[i]&0x7fff);unsigned a=op[0]|op[1]<<8|op[2]<<16;memcpy(g_ram+0xf940+i*128,rom+((a>>16)&31)*0x8000+(a&0x7fff),128);}
      for(unsigned i=0;i<256;i++) main_palette_buffer[i]=(i*29+room*7+variant*23)&0x7fff;
      for(unsigned i=0;i<64;i++)g_ram[0xbdc0+i]=i+room+variant;
      memcpy(attributes_for_tile,rom+0x728ed,0x140);memcpy(attributes_for_tile+0x1c0,rom+0x728ed+0x140,0x40);
      g_ram[0xf345]=variant;
      memcpy(ref_ram,g_ram,sizeof(ref_ram));
      ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
      RunTo(sn,0x828add,0x828000,0,0x30,0x1fd);
      Module07_02_00_InitializeTransition();
      unsigned diffs=0;
      for(unsigned j=16;j<sizeof(ref_ram);j++) if(!(j>minsp&&j<=0x1ff)&&g_ram[j]!=ref_ram[j]) {
        if(diffs++<20)fprintf(stderr,"init WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);
      }
      if(diffs){fprintf(stderr,"week=%u room=%02x prev=%02x variant=%u init diffs=%u\n",week,room,prev,variant,diffs);return 1;}
      assert(subsubmodule_index==1); init_cases++;
      // Entire stage-1 operation, including sprite caching and placement.
      memset(g_ram+0x100,0,0x100); memset(ref_ram+0x100,0,0x100);
      ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
      RunTo(sn,0x828ae9,0x828000,0,0x30,0x1fd);
      Module07_02_01_LoadNextRoom();
      // The room loader uses $7C-$7F/$B7-$B9 as CPU temporaries;
      // sprite decompression publishes transient pointers in $C8-$CD.
      diffs=0;
      for(unsigned j=16;j<sizeof(ref_ram);j++) if(!(j>minsp&&j<=0x1ff)&&!(j>=0x7c&&j<=0x7f)&&!(j>=0xb7&&j<=0xb9)&&!(j>=0xc8&&j<=0xcd)&&g_ram[j]!=ref_ram[j]) {
        if(diffs++<20)fprintf(stderr,"load WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);
      }
      if(diffs){fprintf(stderr,"week=%u room=%02x prev=%02x variant=%u load diffs=%u\n",week,room,prev,variant,diffs);return 1;}
      assert(subsubmodule_index==2 && BYTE(dungeon_room_index2)==room);
      assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
      assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
      assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
      assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
      load_cases++;
      // The upload stages use the direction and quadrant established by an
      // edge transition. Enumerate both backgrounds, retaining each side's
      // independently constructed room and decompressed graphics.
      subsubmodule_index=ref_ram[0xb0]=3;
      overworld_screen_transition=ref_ram[0x418]=d^1;
      dung_cur_quadrant_upload=ref_ram[0x45c]=0;
      static const unsigned starts[]={0x828b15,0x828b56,0x828b41,0x828b56};
      for(unsigned stage=3;stage<=6;stage++) {
        memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
        ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
        RunTo(sn,starts[stage-3],0x828000,0,0x30,0x1fd);
        switch(stage) {
        case 3: Dungeon_InterRoomTrans_State3();break;
        case 4: case 6: Dungeon_InterRoomTrans_State4();break;
        case 5: Dungeon_InterRoomTrans_notDarkRoom();break;
        }
        diffs=0;
        for(unsigned j=16;j<sizeof(ref_ram);j++) if(!(j>minsp&&j<=0x1ff)&&!(j>=0x7c&&j<=0x7f)&&!(j>=0xb7&&j<=0xb9)&&!(j>=0xc8&&j<=0xcd)&&g_ram[j]!=ref_ram[j]) {
          if(diffs++<20)fprintf(stderr,"stage %u WRAM %05x %02x %02x\n",stage,j,g_ram[j],ref_ram[j]);
        }
        if(diffs){fprintf(stderr,"week=%u room=%02x prev=%02x variant=%u stage=%u diffs=%u\n",week,room,prev,variant,stage,diffs);return 1;}
        assert(subsubmodule_index==stage+1);upload_cases++;
        assert(nmi_subroutine_index==1);
        // Invoke the actual NMI upload subroutine (the dispatcher clears $17).
        nmi_subroutine_index=ref_ram[0x17]=0;
        memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
        ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
        RunTo(sn,0x808e76,0x808000,0,0x30,0x1fd);
        NMI_UploadTilemap();
        assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
        assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
        assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
        assert(!memcmp(g_ram+0x1000,ref_ram+0x1000,0x800));
        assert(!nmi_disable_core_updates && !ref_ram[0x710]);
      }
      // Stage 7: palette/translucency and scroll preparation.
      memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
      ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
      RunTo(sn,0x828bbc,0x828000,0,0x30,0x1fd);
      Dungeon_InterRoomTrans_State7();
      diffs=0;
      for(unsigned j=16;j<sizeof(ref_ram);j++) if(!(j>minsp&&j<=0x1ff)&&!(j>=0x7c&&j<=0x7f)&&!(j>=0xb7&&j<=0xb9)&&!(j>=0xc8&&j<=0xcd)&&g_ram[j]!=ref_ram[j]) {
        if(diffs++<40)fprintf(stderr,"stage 7 WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);
      }
      if(diffs){fprintf(stderr,"week=%u room=%02x prev=%02x variant=%u stage=7 diffs=%u\n",week,room,prev,variant,diffs);return 1;}
      assert(subsubmodule_index==8);palette_cases++;
      // Set the scroll target one quadrant ahead, the same distance as
      // an ordinary edge transition, independently on both sides.
      unsigned dir=d^1;
      uint16 target=((dir<2?BG2VOFS_copy2:BG2HOFS_copy2)+256)&0x1fc;
      (&up_down_scroll_target)[dir]=WORD(ref_ram[0x610+dir*2])=target;
      transition_counter=ref_ram[0x126]=0;
      for(unsigned call=0;call<64;call++) {
        memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
        ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
        RunTo(sn,0x82bc84,0x828000,0,0x30,0x1fd);
        DungeonTransition_ScrollRoom();
        diffs=0;
        for(unsigned j=16;j<0x100;j++) if(!(j>=0x7c&&j<=0x7f)&&!(j>=0xb7&&j<=0xb9)&&!(j>=0xc8&&j<=0xcd)&&g_ram[j]!=ref_ram[j]) {
          if(diffs++<20)fprintf(stderr,"scroll DP %02x %02x %02x\n",j,g_ram[j],ref_ram[j]);
        }
        if(memcmp(g_ram+0x200,ref_ram+0x200,0x1fe00)) {
          for(unsigned j=0x200;j<sizeof(ref_ram);j++) if(g_ram[j]!=ref_ram[j]) {
            if(diffs++<20)fprintf(stderr,"scroll WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);
          }
        }
        if(diffs){fprintf(stderr,"week=%u room=%02x prev=%02x variant=%u call=%u scroll diffs=%u\n",week,room,prev,variant,call,diffs);return 1;}
        assert(subsubmodule_index==(call==63?9:8));scroll_calls++;
      }
      scroll_cases++;
      // The last four quadrant uploads: stage 8 prepared BG1, then 9–11
      // alternate BG2/BG1. Run actual DMA between operations.
      static const unsigned final_starts[]={0x828b48,0x828b33,0x828b48};
      for(unsigned stage=8;stage<=11;stage++) {
        if(stage!=8) {
          memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
          ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
          RunTo(sn,final_starts[stage-9],0x828000,0,0x30,0x1fd);
          if(stage==10) Dungeon_InterRoomTrans_State10();else Dungeon_InterRoomTrans_State9();
          diffs=0;
          for(unsigned j=16;j<sizeof(ref_ram);j++) if(!(j>minsp&&j<=0x1ff)&&!(j>=0x7c&&j<=0x7f)&&!(j>=0xb7&&j<=0xb9)&&!(j>=0xc8&&j<=0xcd)&&g_ram[j]!=ref_ram[j]) {
            if(diffs++<20)fprintf(stderr,"stage %u WRAM %05x %02x %02x\n",stage,j,g_ram[j],ref_ram[j]);
          }
          if(diffs){fprintf(stderr,"week=%u room=%02x prev=%02x variant=%u stage=%u diffs=%u\n",week,room,prev,variant,stage,diffs);return 1;}
          assert(subsubmodule_index==stage+1);upload_cases++;
        }
        assert(nmi_subroutine_index==1);
        nmi_subroutine_index=ref_ram[0x17]=0;
        memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
        ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
        RunTo(sn,0x808e76,0x808000,0,0x30,0x1fd);
        NMI_UploadTilemap();
        assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
        assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
        assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
        assert(!memcmp(g_ram+0x1000,ref_ram+0x1000,0x800));
        assert(!nmi_disable_core_updates && !ref_ram[0x710]);
      }
      assert(subsubmodule_index==12 && dung_cur_quadrant_upload==16);
      // Independently construct destination attributes via the normal
      // incremental selector; no reference-derived collision data.
      RunTo(sn,0x8eafa8,0x8eafd6,0,0x34,0x1ff);
      Dungeon_LoadCustomTileAttr();
      assert(!memcmp(attributes_for_tile,ref_ram+0xfe00,0x200));
      unsigned attr_count=0;
      while(overworld_map_state!=5) {
        assert(++attr_count<=70);
        memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
        ref_ram[0x1fd]=0xff;ref_ram[0x1fe]=0x7f;ref_ram[0x1ff]=0x81;
        RunTo(sn,0x81b957,0x818000,0,0x30,0x1fc);
        Dungeon_LoadAttribute_Selectable();
        assert(overworld_map_state==ref_ram[0x200]);
        assert(dung_draw_width_indicator==WORD(ref_ram[0xb2]) && dung_draw_height_indicator==WORD(ref_ram[0xb4]));
        assert(!memcmp(dung_bg2_attr_table,ref_ram+0x12000,0x2000));
        attr_calls++;
      }
      // Finish the state machine with the collision table produced above.
      unsigned stage_calls=0;
      static const unsigned finish_starts[]={0x828b5d,0x82bff7,0x828c20,0x828c3c};
      while(submodule_index==2) {
        unsigned stage=subsubmodule_index;assert(stage>=12 && stage<=15 && ++stage_calls<100);
        memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
        ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
        RunTo(sn,finish_starts[stage-12],0x828000,0,0x30,0x1fd);
        switch(stage) {
        case 12:Dungeon_InterRoomTrans_State12();break;
        case 13:Dungeon_InterRoomTrans_State13();break;
        case 14:Module07_02_FadedFilter();break;
        case 15:Dungeon_InterRoomTrans_State15();break;
        }
        diffs=0;
        for(unsigned j=16;j<sizeof(ref_ram);j++) if(!(j>minsp&&j<=0x1ff)&&!(j>=0x7c&&j<=0x7f)&&!(j>=0xb7&&j<=0xb9)&&!(j>=0xc8&&j<=0xcd)&&g_ram[j]!=ref_ram[j]) {
          if(diffs++<20)fprintf(stderr,"arrival stage %u WRAM %05x %02x %02x\n",stage,j,g_ram[j],ref_ram[j]);
        }
        if(diffs){fprintf(stderr,"week=%u room=%02x prev=%02x variant=%u stage=%u diffs=%u\n",week,room,prev,variant,stage,diffs);return 1;}
        arrival_calls++;
      }
      assert(submodule_index==0||submodule_index==5);assert(subsubmodule_index==0);arrival_cases++;
    }
  }
  unsigned filter_cases=0;
  for(unsigned stage=2;stage<=14;stage+=12) for(unsigned lights=0;lights<4;lights++)
    for(unsigned direction=0;direction<2;direction++) for(unsigned count=0;count<32;count++) {
      // Ascending fades end at 31; descending fades process zero too.
      if(!direction && count==31) continue;
      memset(g_ram,0,0x20000); submodule_index=2;subsubmodule_index=stage;
      dung_want_lights_out=lights&1;dung_want_lights_out_copy=lights>>1;
      darkening_or_lightening_screen=direction*2;
      palette_filter_countdown=count;mosaic_target_level=direction?0:31;
      for(unsigned i=0;i<256;i++){aux_palette_buffer[i]=(i*31+count*13)&0x7fff;main_palette_buffer[i]=direction?0:aux_palette_buffer[i];}
      memcpy(ref_ram,g_ram,sizeof(ref_ram));ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
      RunTo(sn,0x828c20,0x828000,0,0x30,0x1fd);
      Module07_02_FadedFilter();
      // $B7/$B8 is the original filter table pointer.
      unsigned diffs=0;for(unsigned j=16;j<sizeof(ref_ram);j++)if(!(j>minsp&&j<=0x1ff)&&!(j>=0xb7&&j<=0xb8)&&g_ram[j]!=ref_ram[j]){
        if(diffs++<20)fprintf(stderr,"filter WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);
      }
      if(diffs){fprintf(stderr,"week=%u stage=%u lights=%u direction=%u count=%u filter diffs=%u\n",week,stage,lights,direction,count,diffs);return 1;}
      filter_cases++;
    }
  printf("week=%u init=%u prepare=%u filter=%u upload=%u palette=%u scroll=%u calls=%u attrs=%u arrival=%u finish=%u\n",week,init_cases,load_cases,filter_cases,upload_cases,palette_cases,scroll_cases,scroll_calls,attr_calls,arrival_cases,arrival_calls);snes_free(sn);return 0;
}
