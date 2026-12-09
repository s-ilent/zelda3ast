#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"
#include "src/hud.h"
#include "src/messaging.h"

// Explicit synthetic fixtures: select through the original HUD table, then
// independently execute the complete original Y-item dispatch and native call.
// Then interleave the original HUD refill and potion submodule with their
// shared native equivalents. No actor release or enclosing frame is claimed.
static unsigned CompareCall(Snes *sn, uint8 *ref_ram, unsigned bank, unsigned entry,
                            bool long_return, void (*native)(void)) {
  Cpu *c=sn->cpu;c->k=bank;c->db=long_return?0x80:bank;c->pc=entry;
  c->dp=0;c->e=false;c->sp=long_return?0x1fc:0x1fd;
  cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
  memset(g_ram+0x180,0,0x80);memset(ref_ram+0x180,0,0x80);
  if(long_return){ref_ram[0x1fd]=0xff;ref_ram[0x1fe]=0x7f;ref_ram[0x1ff]=bank;}
  else {ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;}
  unsigned steps=0,minsp=c->sp;
  while(c->k!=bank||c->pc!=0x8000||c->sp!=0x1ff){
    assert(++steps<20000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
  }
  native();
  unsigned diff=0;
  if(memcmp(g_ram+16,ref_ram+16,minsp+1-16)||memcmp(g_ram+0x200,ref_ram+0x200,0x1fe00))
    for(unsigned i=16;i<0x20000;i++)if(!(i>minsp&&i<=0x1ff)&&g_ram[i]!=ref_ram[i]){
    if(diff++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);
  }
  if(diff){fprintf(stderr,"entry=%02x:%04x module=%u submodule=%u diff=%u\n",bank,entry,main_module_index,submodule_index,diff);exit(1);}
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
  assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
  assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
  assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
  return steps;
}
int main(int argc, char **argv) {
  assert(argc == 4 || argc == 5);
  unsigned week = atoi(argv[3]); assert(week >= 1 && week <= 4);
  size_t rs, as;
  uint8 *rom = ReadWholeFile(argv[1], &rs), *assets = ReadWholeFile(argv[2], &as);
  assert(rs == 0x100000 && ZeldaInstallAssetPack(assets, as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(ZeldaConfigureAstCampaign(rom, rs, week));
  uint8 ref_ram[0x20000]; Snes *sn = snes_init(ref_ram);
  cart_load(sn->cart, 1, rom, rs, 0x4000);
  if(argc==5){
    // Guard on successful activation, not on owning/selecting the potion.
    unsigned kind=atoi(argv[4]);assert(kind==6||kind==7||kind==8||kind==9);
    memset(g_ram,0,0x20000);hud_cur_item=15;g_ram[0xf34e]=1;
    link_bottle_info[0]=kind;g_ram[0xf36e]=80;g_ram[0xf36f]=24;
    main_module_index=3;player_is_indoors=1;
    filtered_joypad_H=joypad1H_last=kJoypadH_Y;
    Hud_UpdateEquippedItem();Link_HandleYItem();return 2;
  }
  unsigned cases=0, drinks=0, refused=0, guarded=0, steps_total=0;
  unsigned sequences=0, ticks=0, refill_steps=0;
  const uint8 contents[]={0,1,2,3,4,5,9};
  for (unsigned slot=1;slot<=4;slot++)
  for (unsigned kind=0;kind<countof(contents);kind++)
  for (unsigned health=0;health<3;health++)
  for (unsigned magic=0;magic<3;magic++)
  for (unsigned timer=0;timer<2;timer++)
  for (unsigned flags=0;flags<16;flags++)
  for (unsigned indoors=0;indoors<2;indoors++) {
    memset(g_ram,0,sizeof(ref_ram));
    memset(g_zenv.sram,0,0x4000); memset(sn->cart->ram,0,0x4000);
    ppu_reset(g_zenv.ppu); ppu_reset(sn->ppu);
    hud_cur_item=15;
    g_ram[0xf34e]=slot;
    g_ram[0xf34f]=5-slot; // Deliberately conflicting ALTTP bottle selection.
    for(unsigned k=0;k<4;k++)link_bottle_info[k]=2;
    link_bottle_info[slot-1]=contents[kind];
    g_ram[0xf36e]=80; g_ram[0xf36f]=(uint8[]){0,24,80}[health];
    g_ram[0xf370]=(uint8[]){0,64,128}[magic]; g_ram[0xf371]=0xff;
    WORD(g_ram[0x2b6])=timer?1234:0;
    player_is_indoors=indoors; main_module_index=indoors?3:5;
    link_x_coord=0x1280; link_y_coord=0x1280;
    filtered_joypad_H=flags&1?kJoypadH_Y:0;
    joypad1H_last=filtered_joypad_H;
    link_incapacitated_timer=(flags>>1)&1;
    button_mask_b_y=flags&4?0x40:0;
    link_is_bunny_mirror=(flags>>3)&1;
    Hud_UpdateEquippedItem(); assert(current_item_y==11);
    // Successful content-9 activation has an unported effect; ordinary
    // no-input and refused uses are still compared, not masked.
    if(contents[kind]==9 && (flags&7)==1 && !(health==2 && magic==2 && timer)) {guarded++;continue;}
    memcpy(ref_ram,g_ram,sizeof(ref_ram));
    steps_total+=CompareCall(sn,ref_ram,0x87,0x9d25-(week>=3?5:0),false,Link_HandleYItem);
    cases++;
    refused+=sound_effect_1!=0;
    if(main_module_index==10){
      assert(link_bottle_info[slot-1]==2 && saved_module_for_menu==(indoors?3:5));
      drinks++;assert(contents[kind]!=9);
      // Every successful activation is covered above; complete one chain
      // per slot/content/health/magic/timer/environment (normal Y press).
      if(flags==1){
        unsigned n=0;
        while(main_module_index==10){
          assert(++n<300);
          frame_counter=ref_ram[0x1a]=n;
          sound_effect_1=ref_ram[0x12e]=0;sound_effect_2=ref_ram[0x12f]=0;
          refill_steps+=CompareCall(sn,ref_ram,0x8a,0xb9f4-(week>=3?2:0),true,Hud_RefillLogic);
          unsigned entry;void (*handler)(void);
          switch(submodule_index){
            case 4:entry=0xe10a;handler=Module0E_04_RedPotion;break;
            case 8:entry=0xe120;handler=Module0E_08_GreenPotion;break;
            case 9:entry=0xe127;handler=Module0E_09_BluePotion;break;
            default:assert(0);return 1;
          }
          refill_steps+=CompareCall(sn,ref_ram,0x80,entry,true,handler);
          ticks++;
        }
        assert(main_module_index==(indoors?3:5) && !submodule_index);
        if(contents[kind]!=4)assert(g_ram[0xf36e]==g_ram[0xf36f]);
        if(contents[kind]!=3)assert(g_ram[0xf370]==128);
        sequences++;
      }
    }
  }
  printf("week=%u cases=%u drinks=%u refused=%u guarded=%u steps=%u sequences=%u ticks=%u refill_steps=%u\n",week,cases,drinks,refused,guarded,steps_total,sequences,ticks,refill_steps);
  snes_free(sn);return 0;
}
