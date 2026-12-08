#include "src/spc_player.c"
#include "snes/apu.h"
static uint8 rom[0x100000];
static unsigned long long comparisons, writes, samples, nonzero;
static void Load(Apu *a, unsigned offset) {
  const uint8 *p=rom+offset;
  while(p[0]||p[1]) {unsigned len=p[0]|p[1]<<8, dest=p[2]|p[3]<<8;assert(dest+len<=65536&&p+4+len<=rom+sizeof rom);memcpy(a->ram+dest,p+4,len);p+=4+len;}
}
int main(int argc,char **argv) {
  assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f&&fread(rom,1,sizeof rom,f)==sizeof rom&&fgetc(f)==EOF);fclose(f);
  AstStartupSpcBank startup;AstOverworldSpcBank outdoor;AstDungeonSpcBank dungeon;AstAuxiliarySpcBank auxiliary;
  assert(SpcPlayer_ExtractAstStartupBank(rom,sizeof rom,&startup));assert(SpcPlayer_ExtractAstOverworldBank(rom,sizeof rom,&outdoor));assert(SpcPlayer_ExtractAstDungeonBank(rom,sizeof rom,&dungeon));assert(SpcPlayer_ExtractAstAuxiliaryBank(rom,sizeof rom,&auxiliary));
  Apu *a=apu_init();SpcPlayer *p=SpcPlayer_Create();DspRegWriteHistory h;p->reg_write_history=&h;
  for(unsigned bank=0;bank<2;bank++)for(unsigned song=1;song<=27;song++)for(unsigned mode=0;mode<2;mode++) {
    if(bank?(song<16&&song!=11):song>15)continue;
    apu_reset(a);a->romReadable=false;SpcPlayer_InitializeAst(p,&startup);SpcPlayer_CopyVariablesToRam(p);Load(a,0xc8000);
    if(bank){Load(a,0xd8000);CopyUploadBlocks(p,dungeon.stream);}
    a->spc->pc=0x0800;unsigned n=0;while(a->spc->pc!=0x0873&&n++<100000)spc_runOpcode(a->spc);assert(n<100000);
    a->inPorts[0]=p->input_ports[0]=song;
    for(unsigned tick=0;tick<1024;tick++) {
      if(tick%97==31)a->inPorts[2]=p->input_ports[2]=(1+(tick+song)%63)|((tick/97)%4<<6);
      if(tick%151==71)a->inPorts[3]=p->input_ports[3]=(1+(tick+song*3)%63)|((tick/151)%4<<6);
      if(tick%227==111)a->inPorts[1]=p->input_ports[1]=1+(tick/227)%3;
      if(tick==512)a->inPorts[0]=p->input_ports[0]=0xf2;
      if(tick==768)a->inPorts[0]=p->input_ports[0]=0xf3;
      unsigned counts=mode?1+(tick*7+song*3)%15:1;a->hist.count=h.count=0;a->timer[0].counter=counts;
      n=0;do{spc_runOpcode(a->spc);n++;}while(a->spc->pc!=0x0873&&n<100000);assert(n<100000);
      Spc_Loop_Part2(p,counts);Spc_Loop_Part1(p);SpcPlayer_CopyVariablesToRam(p);
      assert(a->hist.count<256&&h.count<256&&a->hist.count==h.count&&!memcmp(a->hist.addr,h.addr,h.count)&&!memcmp(a->hist.val,h.val,h.count));assert(!memcmp(a->dsp->ram,p->dsp->ram,128));
      comparisons++;writes+=h.count;
      if(!mode){for(unsigned i=0;i<64;i++){dsp_cycle(a->dsp);dsp_cycle(p->dsp);}assert(!memcmp(a->dsp->sampleBuffer,p->dsp->sampleBuffer,128*sizeof(int16_t)));for(unsigned i=0;i<128;i++)nonzero+=!!a->dsp->sampleBuffer[i];samples+=128;a->dsp->sampleOffset=p->dsp->sampleOffset=0;}
    }
  }
  SpcPlayer_Initialize(p);assert(!p->original_ast);apu_free(a);dsp_free(p->dsp);free(p);printf("loops=%llu writes=%llu pcm_values=%llu nonzero=%llu\n",comparisons,writes,samples,nonzero);
}
