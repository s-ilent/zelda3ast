#ifdef NDEBUG
#error Differential probes require enabled assertions (compile with -UNDEBUG)
#endif
#include "src/zelda_rtl.h"
#include "src/zelda_cpu_infra.h"
#include "src/assets.h"
#include "src/config.h"
#include "src/sprite.h"
#include "src/util.h"
#include "src/variables.h"
#include "snes/snes.h"
#include "snes/cpu.h"
extern Snes *g_snes;
#ifndef BASELINE
static bool watch_active;
static unsigned watch_written, watch_early, watch_mask = 0xc62c;
void Ast57Watch(uint32_t adr, bool write) {
  if (!watch_active) return;
  unsigned bank=adr>>16, off=adr&0xffff;
  if (!(bank==0x7e || ((bank&0x7f)<0x40 && off<0x2000))) return;
  if (off>=16) { if (off<0xc8 || off>0xcd) return; off=16+off-0xc8; }
  if (!(watch_mask & (1u<<off))) return;
  if (write) watch_written |= 1u<<off;
  else if (!(watch_written & (1u<<off))) watch_early |= 1u<<off;
}
#endif
Config g_config;
void ZeldaApuLock(void) {}
void ZeldaApuUnlock(void) {}
void Die(const char *e) { fprintf(stderr,"Die: %s\n",e); abort(); }
#ifndef BASELINE
static void print_result(const char *stage,EmuAstCompareResult r) {
  printf("%s,%d,%u,%u,%u,%u,%u,%08x,%08x,%08x,%08x,%08x,%02x,%02x,%02x,%02x,%02x%04x,%02x,%02x,%02x,\n",stage,r.status,r.count[0],r.count[1],r.count[2],r.count[3],r.count[4],r.first[0],r.first[1],r.first[2],r.first[3],r.first[4],r.native_module,r.native_submodule,r.reference_module,r.reference_submodule,g_snes->cpu->k,g_snes->cpu->pc,g_ram[0x1a],g_snes->ram[0x1a],g_snes->ram[0xb0]);
}
#endif
#ifdef BASELINE
bool ZeldaInstallAssetPack(uint8 *,size_t);
#endif
static uint32 digest(const void *ptr,size_t n) {
  const uint8 *p=ptr;uint32 h=2166136261u;
  while(n--)h=(h^*p++)*16777619u;
  return h;
}
int main(int argc,char **argv) {
  assert(argc==4);size_t size,asize;uint8 *rom=ReadWholeFile(argv[1],&size), *assets=ReadWholeFile(argv[2],&asize);
  assert(rom && assets && ZeldaInstallAssetPack(assets,asize));
  bool ast=size==0x400000;
#ifndef BASELINE
  if(ast) ZeldaInitializeAst(); else ZeldaInitialize();
#else
  assert(!ast); ZeldaInitialize();
#endif
  ZeldaSetLanguage(NULL);
#ifndef BASELINE
  assert(g_zenv.sram_size == (ast ? 0x4000 : 0x2000));
  link_x_coord_safe_return_lo = 0x12;
  link_y_coord_safe_return_hi = 0x34;
  assert(g_ram[ast ? 0x40 : 0x3f] == 0x12 && g_ram[ast ? 0x3f : 0x40] == 0x34);
  g_ram[0x3f] = g_ram[0x40] = 0;
#endif
#ifndef BASELINE
  if(ast) {
    assert(EmuInitializeAstReference(rom,size));
    assert(Sprite_ConfigureAst(rom,size,rom[0x7fd2]-'0',true));
    assert(ZeldaConfigureAstCampaign(rom,size,rom[0x7fd2]-'0'));
    assert(!EmuAttachAstComparison());
    assert(EmuRunReferenceFrame(0,1));
    assert(EmuAttachAstComparison());
    puts("stage,status,wram,sram,vram,cgram,oam,first_wram,first_sram,first_vram,first_cgram,first_oam,native_module,native_submodule,ref_module,ref_submodule,actual_ref_pc,native_frame,ref_frame,ref_subsubmodule,reference_only_steps");
    if(!strcmp(argv[3],"sentinel")) {
      // Detect real AST-only high SRAM and previously masked RAM.
      g_zenv.sram[0x24ff]^=0x80;
      g_zenv.ram[0x1db20]^=1;
      ((uint8*)g_zenv.ppu->vram)[0x100]^=1;
      ((uint8*)g_zenv.ppu->cgram)[0x100]^=1;
      ((uint8*)g_zenv.ppu->oam)[0x100]^=1;
      EmuAstCompareResult r=EmuCompareAstFrame(0);
      print_result("sentinel",r);assert(r.status==kAstCompare_PreMismatch && r.count[0]==1 && r.count[1]==1 && r.first[0]==0x1db20 && r.first[1]==0x24ff && r.count[2]==1 && r.count[3]==1 && r.count[4]==1 && r.first[2]==0x100 && r.first[3]==0x100 && r.first[4]==0x100);
      assert(EmuCompareAstFrame(0).status==kAstCompare_NotAttached);
    } else if ((!strcmp(argv[3],"boundary") || !strcmp(argv[3],"boundary-corrupt") || !strcmp(argv[3],"post-logo") || !strcmp(argv[3],"tilemap-corrupt") || !strcmp(argv[3],"save-corrupt"))) {
      EmuAstCompareResult r=EmuCompareAstFrameWithIntroScratch(0);
      print_result("intro-scratch",r);
      assert(r.status==kAstCompare_IntroScratchOnly && r.count[0]==7 && r.count[1]==0 && r.count[2]==0 && r.count[3]==0 && r.count[4]==0);
      if (!strcmp(argv[3],"boundary-corrupt")) {
        g_ram[0x4d5] ^= 1;
        r=EmuCompareAstFrameWithIntroScratch(0);
        assert(r.status==kAstCompare_PreMismatch && r.count[0]==8);
        print_result("clock-sentinel",r);
      } else {
        r=EmuCompareAstFrameWithIntroScratch(0);
        assert(r.status==kAstCompare_IntroPresentationBoundary);
        assert(g_snes->cpu->k==0xa8 && g_snes->cpu->pc==0x8000);
        assert(g_zenv.ast_intro_presentation_pending);
        assert(!memcmp(g_zenv.ram+0x15b00,g_snes->ram+0x15b00,1026));
        assert(!r.count[1] && !r.count[2] && !r.count[3] && !r.count[4]);
        for(unsigned i=0;i<0x20000;i++) if(g_zenv.ram[i]!=g_snes->ram[i])
          assert(i==0x0e || i==0x0f || (i>=0x1f0 && i<=0x1ff));
        print_result("intro-presentation-boundary",r);
        if (getenv("AST53_DETAIL")) {
          for(unsigned i=0;i<0x20000;i++) if(g_zenv.ram[i]!=g_snes->ram[i]) fprintf(stderr,"WRAM %05x native=%02x reference=%02x\n",i,g_zenv.ram[i],g_snes->ram[i]);
        }
        if (!strcmp(argv[3],"post-logo") || !strcmp(argv[3],"tilemap-corrupt") || !strcmp(argv[3],"save-corrupt")) {
          uint32 native_hash=digest(g_zenv.ram,0x20000);
          unsigned steps=0;
          do {
            assert(++steps<1000);
            assert(EmuRunReferenceFrame((steps%20==1)?0x108:0,1));
          } while (g_snes->cpu->k!=0x80 || g_snes->cpu->pc!=0x8088);
          assert(digest(g_zenv.ram,0x20000)==native_hash);
          assert(g_snes->ram[0x10]==0 && g_snes->ram[0x11]==1 && g_snes->ram[0xb0]==2);
          // Explicit reference-only bridge. Not a passed native frame.
          printf("reference-only-resume,not-compared,,,,,,,,,,,%02x,%02x,%02x,%02x,%02x%04x,%02x,%02x,%02x,%u\n",g_ram[0x10],g_ram[0x11],g_snes->ram[0x10],g_snes->ram[0x11],g_snes->cpu->k,g_snes->cpu->pc,g_ram[0x1a],g_snes->ram[0x1a],g_snes->ram[0xb0],steps);
          assert(EmuAttachAstComparison());
          assert(!g_zenv.ast_intro_presentation_pending);
          assert(!memcmp(g_zenv.ram,g_snes->ram,0x20000));
          r=EmuCompareAstFrameWithIntroScratch(0);
          print_result("post-presentation-frame",r);
          assert(r.status==kAstCompare_IntroScratchOnly && r.count[0]==7);
          assert(!r.count[1] && !r.count[2] && !r.count[3] && !r.count[4]);
          assert(g_snes->ram[0xb0]==3 && g_ram[0xb0]==3);
          assert(!memcmp(g_zenv.ram+0x2000,g_snes->ram+0x2000,0x4000));
          assert(!memcmp(g_zenv.ram+0xbfc0,g_snes->ram+0xbfc0,50));
          assert(!memcmp(g_zenv.ram+0x10000,g_snes->ram+0x10000,64));
          for(unsigned i=0;i<0x20000;i++) if(g_zenv.ram[i]!=g_snes->ram[i])
            assert(i==2 || i==3 || i==5 || i==9 || i==10 || i==14 || i==15);
          if(getenv("AST53_DETAIL")) {
            unsigned n=0;
            for(unsigned i=0;i<0x20000;i++) if(g_zenv.ram[i]!=g_snes->ram[i] && n++<100) fprintf(stderr,"WRAM %05x native=%02x reference=%02x\n",i,g_zenv.ram[i],g_snes->ram[i]);
            fprintf(stderr,"diff total %u, subsub %02x/%02x\n",n,g_ram[0xb0],g_snes->ram[0xb0]);
          }
          watch_active=true;
          r=EmuCompareAstFrameWithIntroScratch(0);
          watch_active=false;
          print_result("item-graphics-frame",r);
          assert(watch_early==0 && watch_written==0xc62c);
          assert(r.status==kAstCompare_IntroScratchOnly && !r.count[1] && !r.count[2] && !r.count[3] && !r.count[4]);
          assert(g_snes->ram[0xb0]==4 && g_ram[0xb0]==4);
          assert(!memcmp(g_ram+0x9480,g_snes->ram+0x9480,0x2960));
          assert(!memcmp(g_ram+0x14000,g_snes->ram+0x14000,0x600));
          for(unsigned i=0;i<0x20000;i++) if(g_ram[i]!=g_snes->ram[i]) {
            if(getenv("AST53_DETAIL")) fprintf(stderr,"ITEM %05x native=%02x reference=%02x\n",i,g_ram[i],g_snes->ram[i]);
            assert(i<0x10 || (i>=0xc8 && i<=0xcd));
          }
          watch_mask=0;watch_written=watch_early=0;
          for(unsigned i=0;i<16;i++) if(g_ram[i]!=g_snes->ram[i]) watch_mask|=1u<<i;
          for(unsigned i=0xc8;i<=0xcd;i++) if(g_ram[i]!=g_snes->ram[i]) watch_mask|=1u<<(16+i-0xc8);
          watch_active=true;
          r=EmuCompareAstFrameWithIntroScratch(0);
          watch_active=false;
          print_result("follower-graphics-frame",r);
          if(getenv("AST53_DETAIL")) fprintf(stderr,"FOLLOWER mask=%x written=%x early=%x status=%d\n",watch_mask,watch_written,watch_early,r.status);
          assert(!watch_early && watch_mask == (rom[0x7fd2] == '1' ? 0x37d7fc : 0x3fd7fc));
          assert(watch_written == (watch_mask & 0x3fc03f));
          assert(r.status == kAstCompare_IntroScratchOnly && r.count[0] == 17);
          for(unsigned i=0;i<0x20000;i++) if(g_ram[i]!=g_snes->ram[i]) {
            assert((i<16 && (0xd7fc & (1u<<i))) || (i>=0xc8 && i<=0xcd));
            if(getenv("AST53_DETAIL")) fprintf(stderr,"FOLLOWER %05x native=%02x reference=%02x\n",i,g_ram[i],g_snes->ram[i]);
          }
          assert(!r.count[1] && !r.count[2] && !r.count[3] && !r.count[4]);
          assert(g_snes->ram[0xb0]==5 && g_ram[0xb0]==5);
          assert(!memcmp(g_ram+0x14000,g_snes->ram+0x14000,0xc00));
          assert(!memcmp(g_ram+0xb940,g_snes->ram+0xb940,0x400));
          if (!strcmp(argv[3],"tilemap-corrupt")) {
            g_ram[0x4d5] ^= 1;
            r=EmuCompareAstFrameWithIntroScratch(0);
            print_result("tilemap-sentinel",r);
            assert(r.status==kAstCompare_PreMismatch && r.count[0]==18);
            assert(EmuCompareAstFrame(0).status==kAstCompare_NotAttached);
            return 0;
          }
          watch_mask=0;watch_written=watch_early=0;
          for(unsigned i=0;i<16;i++) if(g_ram[i]!=g_snes->ram[i]) watch_mask|=1u<<i;
          for(unsigned i=0xc8;i<=0xcd;i++) if(g_ram[i]!=g_snes->ram[i]) watch_mask|=1u<<(16+i-0xc8);
          watch_active=true;
          r=EmuCompareAstFrameWithIntroScratch(0);
          watch_active=false;
          print_result("tilemap-clear-frame",r);
          if(getenv("AST53_DETAIL")) {
            fprintf(stderr,"TILEMAP mask=%x written=%x early=%x status=%d subsub=%02x/%02x\n",watch_mask,watch_written,watch_early,r.status,g_ram[0xb0],g_snes->ram[0xb0]);
            for(unsigned i=0;i<0x20000;i++) if(g_ram[i]!=g_snes->ram[i]) fprintf(stderr,"TILEMAP %05x native=%02x reference=%02x\n",i,g_ram[i],g_snes->ram[i]);
            for(unsigned i=0;i<0x8000;i++) if(g_zenv.ppu->vram[i]!=g_snes->ppu->vram[i]) {fprintf(stderr,"VRAM %04x native=%04x reference=%04x\n",i,g_zenv.ppu->vram[i],g_snes->ppu->vram[i]); if(i>0x10)break;}
          }
          assert(watch_mask==0x2fd7fc && watch_written==0xf003c && !watch_early);
          assert(r.status==kAstCompare_IntroScratchOnly && r.count[0]==13 && !r.count[1] && !r.count[2] && !r.count[3] && !r.count[4]);
          assert(g_ram[0x11]==2 && g_snes->ram[0x11]==2 && g_ram[0xb0]==6 && g_snes->ram[0xb0]==6);
          for(unsigned i=0;i<0x20000;i++) if(g_ram[i]!=g_snes->ram[i]) assert((i<16 && (0xd7fc & (1u<<i))) || i==0xcd);
          assert(g_zenv.ppu->objTileAdr1==g_snes->ppu->objTileAdr1 && g_zenv.ppu->objTileAdr2==g_snes->ppu->objTileAdr2 && g_zenv.ppu->objSize==g_snes->ppu->objSize);
          for(unsigned i=0;i<0x2000;i++) assert(g_zenv.ppu->vram[i]==0x1ec);
          for(unsigned i=0x6000;i<0x6800;i++) assert(g_zenv.ppu->vram[i]==0x7f);
          if (!strcmp(argv[3],"save-corrupt")) {
            g_zenv.sram[0x2416] ^= 1;
            r=EmuCompareAstFrameWithIntroScratch(0);
            print_result("save-sentinel",r);
            assert(r.status==kAstCompare_PreMismatch && r.count[0]==13 && r.count[1]==1 && r.first[1]==0x2416);
            assert(EmuCompareAstFrame(0).status==kAstCompare_NotAttached);
            return 0;
          }
          const char *fixture=getenv("AST61_FIXTURE");
          if(fixture) {
            uint8 *ss=g_zenv.sram;
            assert(!memcmp(ss,g_snes->cart->ram,0x4000));
            for(unsigned i=0;i<0x500;i++) ss[0x2000+i]=(uint8)(i*13+7);
            ss[0x23e3]=0xaa;ss[0x23e4]=0x55;
            ss[0x240e]=(rom[0x7fd2]-'1')*2;ss[0x240f]=0;
            memcpy(ss+0x2410,g_ram+0x1fff0,4);ss[0x2414]=g_ram[0x1fff9];ss[0x24ff]=0;ss[0x2500]=0;
            if(!strcmp(fixture,"other")) ss[0x240e]^=2;
            else if(!strcmp(fixture,"mismatch")) ss[0x2410]^=1;
            else if(!strcmp(fixture,"stale")) ss[0x2411]=g_ram[0x1fff1]-2;
            else if(!strcmp(fixture,"carry")) {
              ss[0x236e]=0; ss[0x29fa]=1; ss[0x251c]=1; ss[0x286e]=4;
              ss[0x28e5]=0x17; ss[0x28e7]=0x28; ss[0x2849]=0x22; ss[0x285a]=3;
            } else assert(!strcmp(fixture,"warm"));
            // Deliberately identical synthetic SRAM input, before the native frame.
            memcpy(g_snes->cart->ram,ss,0x4000);
          }
          watch_mask=0x20d7fc;watch_written=watch_early=0;watch_active=true;
          r=EmuCompareAstFrameWithIntroScratch(0);
          watch_active=false;
          print_result("intro-save-screen-boundary",r);
          fprintf(stderr,"SAVE %u %u %u %u %u scratch=%x/%x status=%d pc=%02x%04x\n",r.count[0],r.count[1],r.count[2],r.count[3],r.count[4],watch_written,watch_early,r.status,g_snes->cpu->k,g_snes->cpu->pc);
          assert(r.status==kAstCompare_IntroSaveScreenBoundary);
          if(getenv("AST53_DETAIL")) {
            for(unsigned i=0;i<0x4000;i++) if(g_zenv.sram[i]!=g_snes->cart->ram[i]) fprintf(stderr,"SRAM %04x %02x %02x\n",i,g_zenv.sram[i],g_snes->cart->ram[i]);
            for(unsigned i=0;i<0x20000;i++) if(g_ram[i]!=g_snes->ram[i]) fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],g_snes->ram[i]);
          }
          assert(!r.count[1] && !r.count[2] && !r.count[3] && !r.count[4]);
          assert(!watch_early);
          for(unsigned i=0;i<0x20000;i++) if(g_ram[i]!=g_snes->ram[i]) {
            if(getenv("AST53_DETAIL")) fprintf(stderr,"SAVE DIFF %05x %02x %02x\n",i,g_ram[i],g_snes->ram[i]);
            assert(i<16 || i==0xc8 || i==0xca || i==0xcb || i==0xcd || (i>=0x1ef && i<=0x1fd));
          }
          assert(g_snes->cpu->k==0xa4 && g_snes->cpu->pc==0x8371);
          assert(g_zenv.ast_intro_save_pending && !g_zenv.ast_intro_presentation_pending);
          Ppu *a=g_zenv.ppu,*b=g_snes->ppu;
          assert(a->forcedBlank==b->forcedBlank && a->brightness==b->brightness && a->mode==b->mode);
          assert(a->vramPointer==b->vramPointer && a->vramIncrement==b->vramIncrement && a->vramIncrementOnHigh==b->vramIncrementOnHigh);
          assert(a->cgramPointer==b->cgramPointer && a->cgramSecondWrite==b->cgramSecondWrite);
          assert(!memcmp(a->screenEnabled,b->screenEnabled,sizeof a->screenEnabled));
          // Only BG1/2 tile bases/maps are written by this screen.
          for(unsigned i=0;i<2;i++) {
            assert(a->bgLayer[i].hScroll==b->bgLayer[i].hScroll && a->bgLayer[i].vScroll==b->bgLayer[i].vScroll);
            assert(a->bgLayer[i].tilemapAdr==b->bgLayer[i].tilemapAdr && a->bgLayer[i].tileAdr==b->bgLayer[i].tileAdr);
            assert(a->bgLayer[i].tilemapWider==b->bgLayer[i].tilemapWider && a->bgLayer[i].tilemapHigher==b->bgLayer[i].tilemapHigher);
          }
          fprintf(stderr,"SCREEN inactive BG3 tile=%04x/%04x BG4 tile=%04x/%04x carryflag=%u\n",a->bgLayer[2].tileAdr,b->bgLayer[2].tileAdr,a->bgLayer[3].tileAdr,b->bgLayer[3].tileAdr,g_zenv.sram[0x24fa]);
          if(fixture && !strcmp(fixture,"carry")) {
            assert(g_zenv.sram[0x24fa]==1 && g_zenv.sram[0x201c]==1 && g_zenv.sram[0x236e]==4 && g_ram[0x1ffc0]==1);
            if (rom[0x7fd2]=='4') assert(!g_ram[0xf349] && !g_zenv.sram[0x2849] && g_ram[0xf35a]==2 && g_zenv.sram[0x285a]==2);
          }
          assert(!memcmp(g_ram+0x14000,g_snes->ram+0x14000,0x800));
          assert(!memcmp(g_ram+0x16000,g_snes->ram+0x16000,0x1000));
          assert(!memcmp(g_ram+0xf000,g_snes->ram+0xf000,0x500));
          assert(EmuCompareAstFrame(0).status==kAstCompare_NotAttached);
          return 0;
        }
      }
      assert(EmuCompareAstFrame(0).status==kAstCompare_NotAttached);
    } else {
      EmuAstCompareResult r=EmuCompareAstFrame(0);
      print_result("first-frame",r);
      if (getenv("AST53_DETAIL")) {
        for (unsigned i=0;i<0x20000;i++) if(g_zenv.ram[i]!=g_snes->ram[i]) fprintf(stderr,"WRAM %05x native=%02x reference=%02x\n",i,g_zenv.ram[i],g_snes->ram[i]);
        for (unsigned i=0;i<0x8000;i++) if(g_zenv.ppu->vram[i]!=g_snes->ppu->vram[i]) fprintf(stderr,"VRAM %04x native=%04x reference=%04x\n",i,g_zenv.ppu->vram[i],g_snes->ppu->vram[i]);
      }
      assert(r.status==kAstCompare_Diverged && r.count[0]==7 && r.count[1]==0 && r.count[2]==0 && r.count[3]==0 && r.count[4]==0);
      assert(r.native_module==0 && r.native_submodule==1 && r.reference_module==0 && r.reference_submodule==1);
      assert(EmuCompareAstFrame(0).status==kAstCompare_NotAttached);
    }
  } else
#endif
  {
    if (getenv("AST53_US_COMPARE")) assert(EmuInitialize(rom,size));
    for(int i=0;i<atoi(argv[3]);i++) {
      ZeldaRunFrame(0);
      printf("%d,%08x,%08x,%08x,%08x,%08x,%02x,%02x\n",i,digest(g_zenv.ram,0x20000),digest(g_zenv.sram,0x2000),digest(g_zenv.ppu->vram,sizeof(g_zenv.ppu->vram)),digest(g_zenv.ppu->cgram,sizeof(g_zenv.ppu->cgram)),digest(g_zenv.ppu->oam,sizeof(g_zenv.ppu->oam)),g_zenv.ram[0x10],g_zenv.ram[0x11]);
    }
  }
  return 0;
}
