#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Original receipt rendering and message consumers. The common engine owns
// animation tile decompression and the subsequent dialogue renderer.
typedef struct AstReceiptRender {
  uint16_t dungeon_messages[9];
  uint8_t sizes[80], palettes[80], priority[4], coin_frames[3], coin_delays[3];
} AstReceiptRender;

static inline unsigned AstRenderWord(const uint8_t *p) {
  return p[0] | (unsigned)p[1] << 8;
}
static inline void AstRenderStore(uint8_t *p, unsigned v) {
  p[0] = v; p[1] = v >> 8;
}
static inline bool AstReceiptRender_Init(AstReceiptRender *out, const uint8_t *rom, size_t size) {
  if (!out || !rom || size != 0x100000) return false;
  const uint8_t *b8 = rom + 8*0x8000, *b9 = rom + 9*0x8000;
  const uint8_t *ops[] = {b9+0xa49, b8+0x44e9, b8+0x44d3, b8+0x6fc8, b8+0x44a8, b8+0x44a1};
  const unsigned counts[] = {18,80,80,4,3,3};
  const uint8_t *src[6];
  for (unsigned i=0;i<6;i++) {
    unsigned addr = AstRenderWord(ops[i]+1);
    bool long_op = i==1 || i==2;
    if (ops[i][0] != (long_op ? 0xbf : 0xb9) || (long_op && ops[i][3]!=0x89) ||
        addr<0x8000 || addr>0x10000-counts[i]) return false;
    src[i] = (i<3 ? b9 : b8) + addr-0x8000;
  }
  AstReceiptRender t = {0};
  for (unsigned i=0;i<9;i++) t.dungeon_messages[i] = AstRenderWord(src[0]+2*i);
  for (unsigned i=0;i<80;i++) {
    t.sizes[i]=src[1][i]; t.palettes[i]=src[2][i];
    if (t.sizes[i]!=0 && t.sizes[i]!=2) return false;
  }
  for (unsigned i=0;i<4;i++) t.priority[i]=src[3][i];
  for (unsigned i=0;i<3;i++) { t.coin_frames[i]=src[4][i]; t.coin_delays[i]=src[5][i]; }
  *out=t;
  return true;
}

// Original $88:C456/$C45E -> $C47B: ordinary receipt messages first
// run two rewrites, while heart/pendant messages enter directly.
static inline bool AstReceiptOpenMessage(const AstReceiptRender *t, uint8_t *ram, bool direct) {
  if (!t || !ram) return false;
  unsigned msg = AstRenderWord(ram+0x1cf0);
  if (!direct) {
    if (msg==0x39) {
      unsigned palace=ram[0x40c];
      if ((palace&1) || palace>16) return false;
      unsigned replacement=t->dungeon_messages[palace/2];
      if (replacement!=0xffff) msg=replacement;
    }
    if ((msg==0x137 || msg==0x3a || msg==0x97) && AstRenderWord(ram+0x1e88)) {
      AstRenderStore(ram+0x1e88,0);
      msg=0x53;
    }
    AstRenderStore(ram+0x1cf0,msg);
  }
  if (ram[0x10]!=0x0c && ram[0x10]!=0x0a) {
    ram[0x223]=ram[0x1cd8]=0;
    ram[0x11]=2;
    ram[0x10c]=ram[0x10];
    ram[0x10]=0x0a;
  }
  return true;
}

// The same 24-bit fixed-point coordinate arithmetic as Ancilla_MoveY.
// This isolated entry is used by the differential probe; integration can
// reuse Ancilla_MoveY directly instead of maintaining a second live path.
static inline bool AstReceiptMoveY(uint8_t *ram, unsigned k) {
  if (!ram || k>=5) return false;
  unsigned pos=ram[0xc36 + k] | (unsigned)ram[0xbfa + k]<<8 | (unsigned)ram[0xc0e + k]<<16;
  int vel=ram[0xc22 + k]; if (vel>=128) vel-=256;
  pos+=vel*16;
  ram[0xc36 + k]=pos; ram[0xbfa + k]=pos>>8; ram[0xc0e + k]=pos>>16;
  return true;
}

// Original $88:C47B: returns the shared tile decoder's required input,
// or -1 for no decode, -2 for invalid input. Never substitutes a decoded tile.
static inline int AstReceiptCoinFrame(const AstReceiptRender *t, uint8_t *ram, unsigned k) {
  if (!t || !ram || k>=5 || ram[0xc5e + k]>=80) return -2;
  unsigned item=ram[0xc5e + k];
  if (item<0x34 || item>0x36) return -1;
  unsigned frame=ram[0x3a4 + k];
  if (frame>=3) return -2;
  if (!(--ram[0x39f + k]&0x80)) return -1;
  frame=(frame+1)%3;
  ram[0x3a4 + k]=frame; ram[0x39f + k]=t->coin_delays[frame];
  return t->coin_frames[frame];
}

// Original $88:F002 OAM clipping. In particular, a fully off-screen
// coordinate retains the previous X byte and writes Y=$F0.
static inline void AstReceiptOam(uint8_t *oam, uint8_t *ext, unsigned x, unsigned y,
                                 unsigned tile, unsigned flags, unsigned size) {
  if (x<256 && y<256) oam[0]=x;
  oam[1]=(x<256 && y<240) ? y : 0xf0;
  oam[2]=tile; oam[3]=flags; *ext=size;
}

// Original $88:C4B0 through RTS, with actual OAM buffer and size-byte
// pointers allocated by the common engine. Keep the original DP scratch.
static inline bool AstReceiptDraw(const AstReceiptRender *t, uint8_t *ram, unsigned k) {
  if (!t || !ram || k>=5) return false;
  unsigned item=ram[0xc5e + k], floor=ram[0xc7c + k];
  unsigned oam=AstRenderWord(ram+0x90), ext=AstRenderWord(ram+0x92);
  if (item>=80 || floor>=4) return false;
  unsigned size=t->sizes[item], count=size==2 ? 1 : 2;
  if (oam<0x800 || oam>0xa00-4*count || (oam&3) || ext!=0xa20+(oam-0x800)/4) return false;
  unsigned y=(ram[0xbfa + k] | (unsigned)ram[0xc0e + k]<<8)-AstRenderWord(ram+0x122);
  unsigned x=(ram[0xc04 + k] | (unsigned)ram[0xc18 + k]<<8)-AstRenderWord(ram+0x11e);
  y&=0xffff; x&=0xffff;
  AstRenderStore(ram+0x64,t->priority[floor]<<8);
  AstRenderStore(ram,y); AstRenderStore(ram+2,x); AstRenderStore(ram+4,x);
  AstRenderStore(ram+8,y+8);
  ram[0x74]=ram[0xbf0 + k];
  unsigned palette=t->palettes[item];
  if (palette&0x80) palette=ram[0x74];
  unsigned flags=(palette<<1)|0x30;
  AstReceiptOam(ram+oam,ram+ext,x,y,0x24,flags,size);
  if (count==2) {
    y=(y+8)&0xffff;
    AstRenderStore(ram,y);
    AstReceiptOam(ram+oam+4,ram+ext+1,x,y,0x34,flags,0);
  }
  return true;
}
