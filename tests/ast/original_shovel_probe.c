#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"
#include "src/ancilla.h"
#include "src/overworld.h"
#include "src/ast_broadcast.h"
static unsigned native_reads, reference_reads;
static uint8 Counter(void *unused) { return (uint8)(native_reads++ * 73 + 29); }
uint8_t __real_ppu_read(Ppu *, uint8_t);
uint8_t __wrap_ppu_read(Ppu *p, uint8_t adr) {
  if (adr == 0x3c) return (uint8)(reference_reads++ * 73 + 29);
  return __real_ppu_read(p, adr);
}
static uint64_t steps;
static unsigned min_stack;
static unsigned RunEx(Snes *sn, uint8 bank, uint16 pc, uint8 a, uint8 x, uint8 y, bool rtl, bool carry) {
  Cpu *c=sn->cpu;
  c->k=c->db=bank; c->pc=pc; c->dp=0; c->e=false; c->sp=rtl?0x1fc:0x1fd;
  cpu_setFlags(c,0x30|carry); c->a=a; c->x=x; c->y=y;
  sn->ram[c->sp+1]=0xff; sn->ram[c->sp+2]=0x7f; if(rtl)sn->ram[0x1ff]=bank;
  unsigned minsp=c->sp,n=0;
  while(c->k!=bank||c->pc!=0x8000||c->sp!=0x1ff) {
    assert(++n<100000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
  }
  steps+=n;if(minsp<min_stack)min_stack=minsp;return min_stack;
}
static bool Equal(Snes *sn, unsigned minsp) {
  if (!memcmp(g_ram,sn->ram,minsp+1)&&!memcmp(g_ram+0x200,sn->ram+0x200,0x1fe00))return native_reads==reference_reads;
  unsigned diff=0;
  for(unsigned i=0;i<0x20000;i++) {
    if(i>minsp&&i<=0x1ff)continue;
    if(g_ram[i]!=sn->ram[i]){if(diff++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]);}
  }
  return !diff&&native_reads==reference_reads;
}
static unsigned Rom16(const uint8 *rom,unsigned bank,unsigned address) {
  const uint8 *p=rom+(bank&127)*0x8000+(address&0x7fff);return p[0]|p[1]<<8;
}
int main(int argc,char **argv) {
  assert(argc==4||argc==5);unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);
  size_t rs,as;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(rs==0x100000&&ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(ZeldaConfigureAstCampaign(rom,rs,week));assert(Sprite_ConfigureAst(rom,rs,week,false));Sprite_SetAstCounterSource(Counter,NULL);
  uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);
  unsigned prize_entry=(unsigned[]){0xc19e,0xc74c,0xce90,0xc944}[week-1],prizes=0,cases=0,treasures=0;
  if(argc==5) {
    memset(g_ram,0,sizeof(ref));main_module_index=9;
    overworld_screen_index=Rom16(rom,0x9f,prize_entry+0x28);
    WORD(g_ram[0x1e70])=1;word_7E04B2=Rom16(rom,0x9f,prize_entry+8);
    if(!strcmp(argv[4],"no-slot")) AstRental_SpawnDigPrize(-1,true);
    else if(!strcmp(argv[4],"full-sprites")) {
      memset(sprite_state,9,16);AstRental_SpawnDigPrize(0,false);
    } else assert(0);
    assert(!"Expected fail-closed operation");
  }
  for(unsigned selector=0;selector<=16;selector++)for(unsigned variant=0;variant<4;variant++)
  for(unsigned source=0;source<5;source++)for(unsigned dir=0;dir<4;dir++)for(unsigned f=0;f<16;f++) {
    memset(g_ram,0,sizeof(ref));min_stack=0x1ff;native_reads=reference_reads=0;
    unsigned i=selector?selector-1:0,screen=Rom16(rom,0x9f,prize_entry+0x28+2*i),pos=Rom16(rom,0x9f,prize_entry+8+2*i);
    main_module_index=9;overworld_screen_index=screen+(variant==1);overworld_area_index=overworld_screen_index;
    WORD(g_ram[0x1e70])=selector;word_7E04B2=pos+(variant==2?2:0);
    if(variant==3)g_ram[0xf2c0+screen]=0xff;
    link_direction_facing=dir*2;link_x_coord=0x1200+f*17;link_y_coord=0x1250+f*9;BG2HOFS_copy2=0x1200;
    frame_counter=f*7;byte_7E0FA1=f*19;for(unsigned k=0;k<15;k++){sprite_state[k]=9;Sprite_SetX(k,0x1300+k);Sprite_SetY(k,0x1400+k);sprite_z[k]=k;}
    memcpy(ref,g_ram,sizeof(ref));unsigned sp=RunEx(sn,0x9f,prize_entry,0,source,0,true,f&1);
    AstRental_SpawnDigPrize(source,f&1);
    if(!Equal(sn,sp)){fprintf(stderr,"prize w=%u selector=%u v=%u source=%u dir=%u f=%u rng %u/%u\n",week,selector,variant,source,dir,f,native_reads,reference_reads);return 1;}
    cases++;prizes+=sprite_state[15]!=0;treasures+=sprite_type[15]==0xeb;
  }
  printf("week=%u prize_cases=%u prizes=%u treasures=%u steps=%llu\n",week,cases,prizes,treasures,(unsigned long long)steps);fflush(stdout);
  unsigned calls=0,digs=0,stars=0,dirt=0;
  for(unsigned dir=0;dir<4;dir++)for(unsigned owned=0;owned<2;owned++)for(unsigned flags=0;flags<4;flags++)for(unsigned terrain=0;terrain<11;terrain++) {
    memset(g_ram,0,sizeof(ref));min_stack=0x1ff;native_reads=reference_reads=0;
    main_module_index=9;overworld_screen_index=0x10;overworld_area_index=0x10;link_direction_facing=dir*2;
    link_x_coord=0x1240;link_y_coord=0x1240;BG2HOFS_copy2=BG2VOFS_copy2=0x1200;
    tilemap_location_calc_mask=0xfff;overworld_offset_base_y=0x1200;overworld_offset_base_x=0x240;overworld_offset_mask_y=0x3f0;overworld_offset_mask_x=0x7e;
    current_item_y=21;current_item_active=21;g_ram[0xf349]=owned;
    is_standing_in_doorway=flags&1;link_incapacitated_timer=flags>>1;
    uint16 tile=terrain?Rom16(rom,0x9b,0xb8c9+5*(terrain-1)):0;
    for(unsigned j=0;j<4096;j++)overworld_tileattr[j]=tile;
    memcpy(ref,g_ram,sizeof(ref));
    for(unsigned f=0;f<45;f++) {
      filtered_joypad_H=ref[0xf4]=f==0?0x40:0;joypad1H_last=ref[0xf0]=f==0?0x40:0;
      unsigned sp=RunEx(sn,0x87,0x9d25-(week>=3?5:0),0,0,0,false,false);
      Link_HandleYItem();calls++;
      if(!Equal(sn,sp)){fprintf(stderr,"shovel w=%u dir=%u owned=%u flags=%u terrain=%u f=%u\n",week,dir,owned,flags,terrain,f);return 1;}
      if(f==7){digs+=word_7E04B2!=0;stars+=ancilla_type[4]==0x16;dirt+=ancilla_type[4]==0x17;}
    }
  }
  printf("week=%u shovel_calls=%u digs=%u stars=%u dirt=%u steps=%llu\n",week,calls,digs,stars,dirt,(unsigned long long)steps);fflush(stdout);
  unsigned allocations=0,effects=0,closed=0;
  for(unsigned type=0x16;type<=0x17;type++)for(unsigned dir=0;dir<4;dir++)for(unsigned occupied=0;occupied<5;occupied++)
  for(unsigned pos=0;pos<8;pos++)for(unsigned floor=0;floor<2;floor++)for(unsigned sort=0;sort<2;sort++)for(unsigned mode=0;mode<2;mode++) {
    memset(g_ram,0,sizeof(ref));min_stack=0x1ff;native_reads=reference_reads=0;
    main_module_index=9;link_direction_facing=dir*2;link_position_mode=1;
    if(mode)link_item_in_hand=2;
    link_x_coord=0x1200+(uint8[]){0,4,12,64,128,230,250,255}[pos];
    link_y_coord=0x1200+(uint8[]){0,4,12,64,128,230,250,255}[7-pos];
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200;link_is_on_lower_level=link_is_on_lower_level_mirror=floor;
    sort_sprites_setting=sort;oam_priority_value=0x2000;
    if(occupied==1)ancilla_type[4]=0x31;
    if(occupied==2)ancilla_type[4]=type;
    if(occupied==3)memset(ancilla_type,0x20,5);
    if(occupied==4){memset(ancilla_type,0x20,5);ancilla_type[0]=0x3c;}
    memcpy(ref,g_ram,sizeof(ref));
    unsigned sp=RunEx(sn,0x89,type==0x16?0x8024:0x907d,type,0,0,true,false);
    if(type==0x16)Ancilla_AddHitStars(type,0);else AncillaAdd_ShovelDirt(type,0);
    if(!Equal(sn,sp)){fprintf(stderr,"allocation w=%u type=%02x dir=%u occupied=%u pos=%u floor=%u sort=%u mode=%u\n",week,type,dir,occupied,pos,floor,sort,mode);return 1;}
    allocations++;
    if(occupied==2)continue;
    int k=4;while(k>=0&&ancilla_type[k]!=type)--k;if(k<0)continue;
    for(unsigned frame=0;frame<48&&ancilla_type[k];frame++) {
      Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;
      WORD(ref[0x90])=0x800;WORD(ref[0x92])=0xa20;
      const uint16 bases[]={0x30,0x1d0,0,0x30,0x120,0x140};memcpy(ref+0xfe0,bases,sizeof(bases));
      cur_object_index=ref[0xfa0]=k;
      submodule_index=ref[0x11]=(mode&&frame>=4&&frame<8)?1:0;
      sp=RunEx(sn,0x88,0x8348,type,k,0,false,false);Ancilla_ExecuteOne(type,k);
      if(!Equal(sn,sp)){fprintf(stderr,"effect w=%u type=%02x dir=%u occupied=%u pos=%u floor=%u sort=%u mode=%u frame=%u slot=%d\n",week,type,dir,occupied,pos,floor,sort,mode,frame,k);return 1;}
      effects++;
    }
    assert(!ancilla_type[k]);closed++;
  }
  printf("week=%u allocations=%u effects=%u lifecycles=%u steps=%llu\n",week,allocations,effects,closed,(unsigned long long)steps);snes_free(sn);return 0;
}
