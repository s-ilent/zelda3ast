#!/usr/bin/env python3
"""Cold reset prefix, independently native and original, with private inputs."""
import hashlib
import json
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

here = Path(__file__).resolve().parent
source = here.parents[1]


def main():
    if len(sys.argv) != 3:
        raise SystemExit('usage: run_reset_compare.py PRIVATE_CORPUS PRIVATE_RESULTS')
    corpus, out = (Path(p).resolve() for p in sys.argv[1:])
    out.mkdir(parents=True, exist_ok=True)
    hashes = json.loads((here / 'input-hashes.json').read_text())
    with tempfile.TemporaryDirectory() as tmp:
        t = Path(tmp)
        src = t / 'zelda3'
        src.mkdir()
        tracked = subprocess.check_output(['git', 'ls-files', '-z'], cwd=source).decode().split('\0')
        for name in tracked:
            if name.startswith(('src/', 'snes/', 'third_party/', 'assets/', 'other/')):
                p = source / name
                if p.is_file():
                    target = src / name
                    target.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(p, target)
        with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
            def extract(key, pattern, path):
                matches = [n for n in z.namelist() if pattern in n]
                if len(matches) != 1:
                    raise ValueError(f'{key}: expected exactly one input')
                b = z.read(matches[0])
                if hashlib.sha256(b).hexdigest() != hashes[key]:
                    raise ValueError(f'{key}: input revision mismatch')
                path.write_bytes(b)
            extract('us', '(U)', src / 'zelda3.sfc')
            for w in range(1, 5):
                extract(f'original_w{w}', f'Dai-{w}-wa', t / f'original{w}.rom')
                extract(f'supplement_w{w}', f'(Week {w})', t / f'supplement{w}.rom')
        subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'],
                       cwd=src, check=True, stdout=subprocess.DEVNULL)
        inc = t / 'include'
        inc.mkdir()
        (inc / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
        units = [str(p.relative_to(src)) for p in sorted((src / 'src').glob('*.c'))
                 if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
        units += [str(p.relative_to(src)) for p in sorted((src / 'snes').glob('*.c'))]
        units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
        exe = t / 'reset_probe'
        subprocess.run(['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.',
                        '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT',
                        str(here / 'original_reset_probe.c'), *units,
                        '-Wl,--gc-sections,--wrap=snes_cpuRead,--wrap=snes_cpuWrite', '-lm', '-o', str(exe)], cwd=src, check=True)
        rows = []
        nmi_rows = []
        first_main_rows = []
        main_nmi_rows = []
        intro_rows = []
        graphics_rows = []
        for w in range(1, 5):
            args = [str(exe), str(t / f'original{w}.rom'),
                    str(t / f'supplement{w}.rom'), str(src / 'zelda3_assets.dat'), str(w)]
            expected = f'{w},29,808b6f,01f8,7,0,0,0,0,0,needs-bsx-detection'
            row = subprocess.check_output(args, text=True, timeout=30).strip()
            if row != expected:
                raise RuntimeError(f'week {w}: unexpected reset result: {row}')
            rows.append(row)
            for modem, steps, state in [('idle', 5744, '0,0e19,00,00'),
                                         ('unavailable', 5716, '1,ffff,12,05')]:
                actual = subprocess.check_output(args + [modem], text=True, timeout=30).splitlines()
                nmi = (f'{w},{steps},808088,01ff,2,0,0,0,0,0,{modem},{state},'
                       f'{(w - 1) * 2},needs-first-nmi')
                if actual != [expected, nmi]:
                    raise RuntimeError(f'week {w}/{modem}: unexpected startup result: {actual}')
                nmi_rows.append(nmi)
                for input_hex in ('0000', '0102'):
                    actual = subprocess.check_output(args + [modem, input_hex], text=True, timeout=30).splitlines()
                    raw, vraw = (10, 5) if w == 1 else (11, 6)
                    first_main = (f'{w},{modem},{input_hex},310,808088,01ee,{raw},0,{vraw},0,'
                                  '0,0,0,needs-first-main')
                    if actual != [expected, nmi, first_main]:
                        raise RuntimeError(f'week {w}/{modem}/{input_hex}: unexpected first NMI result: {actual}')
                    first_main_rows.append(first_main)
                    main_steps = 80709 if modem == 'idle' else 80924
                    main = f'{w},{modem},{input_hex},0,{main_steps},808088,01f4,21,37,0,{vraw},0,0,0,0'
                    second_nmi = f'{w},{modem},{input_hex},1,212,808088,01ee,14,34,0,{vraw},0,0,0,0'
                    actual = subprocess.check_output(args + [modem, input_hex, 'main'], text=True, timeout=30).splitlines()
                    step2 = 460817 if modem == 'idle' else 460824
                    step3 = 1025028 if modem == 'idle' else 1025035
                    raw3, dp3 = (19, '412c') if input_hex == '0000' else (21, '412f')
                    intro = [f'{w},{modem},{input_hex},0,{step2},808088,01f5,22,c70f,0,{vraw},0,0,0,0,0000,0000',
                             f'{w},{modem},{input_hex},1,185,808088,01ee,18,c70c,0,{vraw},0,0,0,0,0000,0000',
                             f'{w},{modem},{input_hex},2,{step3},808088,01f3,{raw3},{dp3},0,{vraw},0,0,0,0,c60f,0000']
                    extra = 7 if modem == 'unavailable' else 0
                    item_mask = '37' if w == 1 else '3f'
                    raw_item = 32 if w == 1 else 33
                    raw_tile, dp_tile = (22, '14f5') if input_hex == '0000' else (23, '14f7')
                    written0 = '000000' if input_hex == '0000' else '000003'
                    gfx = [f'{w},{modem},{input_hex},0,185,808088,01ee,16,412c,00,0,{vraw},0,0,0,0,{written0},000000',
                           f'{w},{modem},{input_hex},1,{(169469 if w == 1 else 180347) + extra},808088,01f3,{raw_item},14ff,{item_mask},0,{vraw},0,0,0,0,00412c,000000',
                           f'{w},{modem},{input_hex},2,185,808088,01ee,{raw_item-8},14fc,{item_mask},0,{vraw},0,0,0,0,000003,000000',
                           f'{w},{modem},{input_hex},3,{40038+extra},808088,01f5,28,14f7,2f,0,{vraw},0,0,0,0,{item_mask}003c,000000',
                           f'{w},{modem},{input_hex},4,185,808088,01ee,23,14f4,2f,0,{vraw},0,0,0,0,000003,000000',
                           f'{w},{modem},{input_hex},5,{931+extra},808088,01f5,{raw_tile},{dp_tile},20,0,0,0,0,0,0,0f0034,000000']
                    if actual != [expected, nmi, first_main, main, second_nmi, *intro, *gfx]:
                        raise RuntimeError(f'week {w}/{modem}/{input_hex}: unexpected main/NMI result: {actual}')
                    main_nmi_rows.extend([main, second_nmi])
                    intro_rows.extend(intro)
                    graphics_rows.extend(gfx)
        (out / 'original-reset-prefix.csv').write_text(
            'week,steps,reference_pc,sp,wram_raw,wram_outside_stack,sram,vram,cgram,oam,status\n'
            + '\n'.join(rows) + '\n')
        (out / 'original-first-nmi-wait.csv').write_text(
            'week,steps,reference_pc,sp,wram_raw,wram_outside_stack,sram,vram,cgram,oam,'
            'modem,unavailable,timeout_hex,hour_hex,minute_hex,episode_index,status\n'
            + '\n'.join(nmi_rows) + '\n')
        (out / 'original-first-nmi-return.csv').write_text(
            'week,modem,input_hex,steps,reference_pc,min_sp,wram_raw,wram_outside_stack,'
            'vram_raw_words,vram_outside_stack_dma,sram,cgram,oam,status\n'
            + '\n'.join(first_main_rows) + '\n')
        (out / 'original-first-main-second-nmi.csv').write_text(
            'week,modem,first_input_hex,phase,steps,reference_pc,min_sp,wram_raw,dp_diff_mask_hex,'
            'wram_outside_dp_stack,vram_raw_words,vram_outside_prior_stack_dma,sram,cgram,oam\n'
            + '\n'.join(main_nmi_rows) + '\n')
        (out / 'original-dialogue-glyph-boot.csv').write_text(
            'week,modem,first_input_hex,stage,steps,reference_pc,min_sp,wram_raw,dp_diff_mask_hex,'
            'wram_outside_dp_stack,vram_raw_words,vram_outside_prior_stack_dma,sram,cgram,oam,'
            'second_main_dp_written_hex,second_main_dp_read_early_hex\n'
            + '\n'.join(intro_rows) + '\n')
        (out / 'original-graphics-tilemap-boot.csv').write_text(
            'week,modem,first_input_hex,stage,steps,reference_pc,min_sp,wram_raw,dp_diff_mask_hex,'
            'decomp_diff_mask_hex,wram_outside_scratch_stack,vram_raw_words,vram_outside_prior_stack_dma,'
            'sram,cgram,oam,prior_scratch_written_hex,prior_scratch_read_early_hex\n'
            + '\n'.join(graphics_rows) + '\n')
        print('204 cold-start checkpoints passed (96 new graphics/tilemap checkpoints); not boot-to-gameplay')


if __name__ == '__main__':
    main()
