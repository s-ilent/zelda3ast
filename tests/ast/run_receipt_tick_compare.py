#!/usr/bin/env python3
"""Consecutive $22 routine differential; headless source-excerpt build.

Uses the actual shared motion, graphics, palette, and save functions, not
no-op consumers. The adapter models engine globals and external dialogue
pause only. It is NOT a substitute for the mandatory full engine gate.
"""
import argparse
import concurrent.futures
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile


def extract(source, signature, terminator='\n}'):
    begin = source.index(signature)
    return source[begin:source.index(terminator, begin) + len(terminator)]


def main():
    here = Path(__file__).resolve().parent
    root = here.parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('corpus', type=Path)
    parser.add_argument('--save-source', type=Path,
                        help='before B/C reconciliation, exact merged C save source or function excerpt')
    args = parser.parse_args()
    ancilla = (root / 'src/ancilla.c').read_text()
    gfx = (root / 'src/load_gfx.c').read_text()
    save_source = args.save_source or root / 'src/ast_broadcast.c'
    save = extract(save_source.read_text(), 'uint16_t AstBroadcast_CommitWorkingSave(')
    if args.save_source:
        assert hashlib.sha256(save.encode()).hexdigest() == 'd1b502cf641c9eece2a1fb58970a96c71a1d16d830a958b6f390b980bd00c478'
    # Only environment definitions are synthetic. Compile the actual engine
    # bodies from the checkout, preserving the production integration wrapper.
    adapter = r'''
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include "src/ast_receipt_tick.h"
typedef uint8_t uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef int8_t int8;
#define WORD(x) (*(uint16 *)&(x))
uint8 g_ram[0x20000];
static bool ZeldaAstOriginalCampaign(void) { return true; }
#define ancilla_y_subpixel (g_ram+0xc36)
#define ancilla_y_lo (g_ram+0xbfa)
#define ancilla_y_hi (g_ram+0xc0e)
#define ancilla_y_vel (g_ram+0xc22)
static struct { uint8 *sram; } g_zenv;
static struct { bool ready; uint8 palette_bank[0x1f00]; } ast_tilesets;
#define link_armor g_ram[0xf35b]
#define link_item_gloves g_ram[0xf354]
#define main_palette_buffer ((uint16*)(g_ram+0xc500))
#define aux_palette_buffer ((uint16*)(g_ram+0xc300))
#define flag_update_cgram_in_nmi g_ram[0x15]
#define Die(x) abort()
void TestPaletteConfigure(const uint8 *rom, uint8 *sram) {
  memcpy(ast_tilesets.palette_bank,rom+27*0x8000+0x4900,sizeof(ast_tilesets.palette_bank));
  ast_tilesets.ready=true;g_zenv.sram=sram;
}
#define ancilla_item_to_link (g_ram+0xc5e)
#define ancilla_step (g_ram+0xc54)
#define ancilla_aux_timer (g_ram+0x3b1)
#define flag_is_link_immobilized g_ram[0x2e4]
#define submodule_index g_ram[0x11]
unsigned saves, apu_reads;
uint8_t zelda_read_apui00(void);
static void WriteWord(uint8_t *p, uint16_t v) {
  p[0] = (uint8_t)v;
  p[1] = (uint8_t)(v >> 8);
}
'''
    adapter += '\n' + save + '\n'
    adapter += 'void ZeldaAstCommitWorkingSave(void) { AstBroadcast_CommitWorkingSave(g_ram,g_zenv.sram); saves++; }\n'
    adapter += extract(gfx, 'static const uint16 kDecodeAnimatedSpriteTile_Tab[57]', '\n};') + '\n'
    for sig in ('void Expand3To4High(', 'void WriteTo4BPPBuffer_at_7F4000(',
                'static const uint16 *AstPaletteWords(', 'static unsigned AstPaletteByte(',
                'static unsigned AstPaletteWord(', 'void Palette_LoadMultiple_Arbitrary(',
                'static void AstPaletteAvatar(', 'void ZeldaAstReceiptArmorPalette('):
        adapter += extract(gfx, sig) + '\n'
    adapter += extract(ancilla, 'void Ancilla_MoveY(') + '\n'
    adapter += ancilla[ancilla.index('static AstReceiptLifecycle ast_receipt_lifecycle;'):
                       ancilla.index('void Ancilla22_ItemReceipt(')]
    hashes = json.loads((here / 'input-hashes.json').read_text())
    with tempfile.TemporaryDirectory() as tmp, zipfile.ZipFile(args.corpus / 'AST-PC-Corpus.zip') as z:
        work = Path(tmp)
        unit = work / 'adapter.c'
        unit.write_text(adapter)
        probe = work / 'probe'
        subprocess.run(['cc', '-O2', '-I.', 'snes/cpu.c', str(here / 'original_receipt_tick_probe.c'),
                        str(unit), '-o', str(probe)], cwd=root, check=True)
        for week in range(1, 5):
            names = [n for n in z.namelist() if f'Dai-{week}-wa' in n and n.endswith('.bs')]
            assert len(names) == 1
            rom = z.read(names[0])
            assert hashlib.sha256(rom).hexdigest() == hashes[f'original_w{week}']
            (work / f'original{week}.bs').write_bytes(rom)

        def run(week):
            result = subprocess.run([str(probe), str(work / f'original{week}.bs'), str(week)],
                                    capture_output=True, text=True, timeout=180)
            if result.returncode:
                print(result.stderr, file=sys.stderr)
                result.check_returncode()
            fields = dict(pair.split('=') for pair in result.stdout.split())
            assert int(fields['week']) == week and int(fields['sequences']) == 4880
            assert int(fields['ticks']) == 229750 and int(fields['saves']) == 4820
            assert int(fields['messages']) == 2540 and int(fields['apu_reads']) == 150
            return result.stdout

        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            for output in pool.map(run, range(1, 5)):
                print(output, end='', flush=True)


if __name__ == '__main__':
    main()
