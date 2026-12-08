/* Test-only reference WRAM lifetime observer. Included after compare_probe.c.
 * No reads/writes of game state; first physical bus access is observed at the
 * actual snes.c memory operation (including the $2180 WRAM port).
 */
#ifndef AST_LIFETIME_WATCH_H
#define AST_LIFETIME_WATCH_H

#include <assert.h>
#include <string.h>

typedef struct {
  unsigned char pending, kind, native, reference, value;
  unsigned pc, opcode_pc;
} AstLifeByte;
static AstLifeByte life_bytes[512];
static unsigned life_week, life_identity, life_frame, life_pc;
static const char *life_stage;
static unsigned life_opcode_pc, life_current_frame;
static bool life_enabled;
static Snes *life_target;
static AstLifeByte life_floor;
/* Specific observed frame-boundary read: 16-bit LDA $7FFFFF wraps the
 * high byte to mirrored $800000, then AND #$00FF discards it. Continue
 * observing after the discarded read, without changing comparison masks. */
static unsigned life_discard_state, life_discard_count, life_discard_a;
static AstLifeByte life_after_discard;
static bool life_floor_active, life_floor_entered;
static unsigned life_floor_sp, life_floor_return, life_floor_count, life_floor_start_frame;
static unsigned life_floor_entry, life_floor_caller;

/* Called before the actual reference bus operation, never for fixture writes. */
void AstLifeAccess(Snes *sn, unsigned offset, bool write, uint8_t value) {
  if (!life_enabled || sn!=life_target || offset >= 512) return;
  AstLifeByte *b = &life_bytes[offset];
  unsigned pc = ((unsigned)sn->cpu->k << 16) | sn->cpu->pc;
  if (b->pending && !b->kind) {
    b->kind = write ? 'W' : 'R'; b->pc = pc; b->opcode_pc = life_opcode_pc; b->value = value;
  }
  if (offset == 0 && life_bytes[0].pending) {
    if (!life_discard_state && !life_discard_count && !write &&
        life_opcode_pc==0x808a78 && pc==0x808a7c && !sn->cpu->mf &&
        life_bytes[0].kind=='R' && life_bytes[0].opcode_pc==life_opcode_pc) {
      life_discard_state=1;
    } else if (life_discard_count && !life_after_discard.kind) {
      life_after_discard.kind=write?'W':'R';life_after_discard.pc=pc;
      life_after_discard.opcode_pc=life_opcode_pc;life_after_discard.value=value;
    }
  }
  if (offset == 0 && life_floor_active && !life_floor.kind) {
    life_floor.kind = write ? 'W' : 'R'; life_floor.pc = pc;
    life_floor.opcode_pc = life_opcode_pc; life_floor.value = value;
  }
}

static void life_emit(const char *next) {
  if (!life_stage) return;
  for (unsigned i=0; i<512; ++i) {
    AstLifeByte *b = &life_bytes[i];
    if (!b->pending) continue;
    fprintf(stderr, "LIFE,%u,%u,%u,%s,%s,%06x,%04x,%02x,%02x,%c,%06x,%06x,%02x\n",
        life_week,life_identity,life_frame,life_stage,next,life_pc,i,b->native,b->reference,
        b->kind ? b->kind : 'U',b->pc,b->opcode_pc,b->value);
  }
  if (life_discard_count) {
    assert(life_discard_state==0 && life_discard_count==1);
    fprintf(stderr,"LIFE_DISCARD,%u,%u,%u,%s,%s,%c,%06x,%06x,%02x\n",
        life_week,life_identity,life_frame,life_stage,next,
        life_after_discard.kind?life_after_discard.kind:'U',life_after_discard.pc,
        life_after_discard.opcode_pc,life_after_discard.value);
  }
  life_discard_count=0;memset(&life_after_discard,0,sizeof(life_after_discard));
  memset(life_bytes,0,sizeof(life_bytes));
  life_stage = NULL;
}

static void life_boundary(Snes *sn, unsigned frame, const char *stage) {
  life_emit(stage);
  life_frame=frame; life_stage=stage;
  life_pc=((unsigned)sn->cpu->k<<16)|sn->cpu->pc;
  /* All low-WRAM discrepancies, not just a hardcoded list of masks. The
   * original probe still independently rejects non-excluded differences. */
  unsigned low=0,high=0;
  for (unsigned i=0;i<512;++i) if (g_ram[i]!=sn->ram[i]) {
    life_bytes[i].pending=1; life_bytes[i].native=g_ram[i]; life_bytes[i].reference=sn->ram[i];low++;
  }
  // Explicitly count out-of-observer mismatches, even at intermediate prefixes.
  for(unsigned i=512;i<0x20000;++i) if(g_ram[i]!=sn->ram[i])high++;
  fprintf(stderr,"LIFE_BOUNDARY,%u,%u,%u,%s,%06x,%u,%u\n",life_week,life_identity,frame,stage,life_pc,low,high);
}

static void life_floor_emit(const char *next) {
  if (!life_floor_active) return;
  fprintf(stderr,"LIFE_HUD,%u,%u,%u,%u,%s,%06x,%06x,%02x,%c,%06x,%06x,%02x\n",
      life_week,life_identity,life_floor_count,life_floor_start_frame,next,
      life_floor_entry,life_floor_caller,life_floor.reference,
      life_floor.kind?life_floor.kind:'U',life_floor.pc,life_floor.opcode_pc,life_floor.value);
  life_floor_active=false;
}

static void life_bus_selftest(Snes *sn) {
  life_target=sn;life_enabled=true;
  life_bytes[16].pending=1;
  snes_write(sn,0x7e0010,0x5a);
  assert(life_bytes[16].kind=='W' && life_bytes[16].value==0x5a);
  life_bytes[16].kind=0;
  assert(snes_read(sn,0x800010)==0x5a && life_bytes[16].kind=='R');
  life_bytes[16].kind=0;
  snes_write(sn,0x7f0010,0x77);
  assert(!life_bytes[16].kind);
  sn->ramAdr=16;
  snes_writeBBus(sn,0x80,0x6b);
  assert(life_bytes[16].kind=='W' && life_bytes[16].value==0x6b && sn->ramAdr==17);
  life_bytes[16].kind=0;sn->ramAdr=16;
  assert(snes_readBBus(sn,0x80)==0x6b && life_bytes[16].kind=='R' && sn->ramAdr==17);
  memset(life_bytes,0,sizeof(life_bytes));life_enabled=false;
  fputs("LIFE_BUS_SELFTEST,PASS\n",stderr);
}

static void life_begin(Snes *sn,unsigned week,unsigned id) {
  assert(!life_stage && !life_floor_active && !life_floor_entered);
  life_week=week;life_identity=id;life_frame=0;life_floor_count=0;
  life_target=sn;life_opcode_pc=0;life_current_frame=0;life_enabled=true;
}

/* Synthetic interrupt-frame writes are not reference bus writes. Treat them
 * as a distinct termination of the observation, never as evidence of death. */
static void life_host_write(unsigned offset) {
  if (offset < 512 && life_bytes[offset].pending && !life_bytes[offset].kind)
    life_bytes[offset].kind='H';
}

static void life_end(void) {
  life_emit("end");life_floor_emit("end");
  assert(!life_floor_entered && !life_discard_state);life_enabled=false;life_target=NULL;
}

/* Watch real caller/return paths, not a fabricated successor to an isolated
 * Hud_FloorIndicator fixture. On entry recover the long return PC from the
 * actual reference stack; recognize return only at that PC and restored SP.
 * Frame count is the upcoming logical frame when called within the loop. */
static int life_run_opcode(Cpu *c) {
  Snes *sn=(Snes *)c->mem;
  life_opcode_pc=((unsigned)c->k<<16)|c->pc;
  if (life_enabled && life_opcode_pc == (life_week<3 ? 0x8ab728 : 0x8ab726)) {
    assert(!life_floor_entered && c->sp<=0x1fc);
    life_floor_entered=true;life_floor_sp=c->sp+3;
    life_floor_return=((unsigned)sn->ram[c->sp+3]<<16) |
        ((1u+sn->ram[c->sp+1]+((unsigned)sn->ram[c->sp+2]<<8))&0xffff);
    life_floor_entry=life_opcode_pc;
  }
  if (life_discard_state==2) assert(life_opcode_pc==0x808a7c && !c->mf && c->a==life_discard_a);
  int result=cpu_runOpcode(c);
  if (life_discard_state==1) {
    assert(life_opcode_pc==0x808a78 && c->k==0x80 && c->pc==0x8a7c && !c->mf);
    assert((c->a>>8)==life_bytes[0].reference);
    life_discard_a=c->a;life_discard_state=2;
  } else if (life_discard_state==2) {
    assert(c->k==0x80 && c->pc==0x8a7f && !c->mf && c->a==(life_discard_a&255));
    assert(!c->n && c->z==(c->a==0));
    life_discard_state=0;life_discard_count++;
  }
  if (life_floor_entered && c->sp==life_floor_sp &&
      (((unsigned)c->k<<16)|c->pc)==life_floor_return) {
    life_floor_emit("next-hud-return");
    life_floor_entered=false;life_floor_active=true;life_floor_count++;
    life_floor_caller=life_floor_return;life_floor_start_frame=life_current_frame;
    memset(&life_floor,0,sizeof(life_floor));life_floor.reference=sn->ram[0];
  }
  return result;
}
#define cpu_runOpcode life_run_opcode
#endif
