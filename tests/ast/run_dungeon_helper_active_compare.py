#!/usr/bin/env python3
"""Original AST D3 active indoor helper and connected Week 1 approach and avatar DMA."""
import argparse
import csv
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import resource
import shutil
import subprocess
import sys
import tempfile
import zipfile

from run_export_gate import copy_verified, git_hash


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('corpus', type=Path)
    parser.add_argument('results', type=Path)
    parser.add_argument('--manifest', type=Path, help='authenticated export manifest rather than Git checkout')
    parser.add_argument('--jobs', type=int, default=4)
    args = parser.parse_args()
    assert __debug__ and args.jobs > 0
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    here = Path(__file__).resolve().parent
    source = here.parents[1]
    corpus, out = args.corpus.resolve(), args.results.resolve()
    assert not out.is_relative_to(source)
    out.mkdir(parents=True, exist_ok=True)
    assert not any(out.iterdir()), 'Use a fresh private results directory'
    hashes = json.loads((here / 'input-hashes.json').read_text())
    with tempfile.TemporaryDirectory() as tmp:
        t = Path(tmp)
        src = t / 'zelda3'; src.mkdir()
        if args.manifest:
            manifest = json.loads(args.manifest.read_text())
            copy_verified(source, src, t / 'gate-tests', manifest, {})
            for name in ('original_dungeon_helper_active_probe.c', 'run_dungeon_helper_active_compare.py', 'compare_probe.c', 'original_basement_progression_probe.c', 'original_avatar_dma_probe.c', 'input-hashes.json'):
                assert git_hash('blob', (here / name).read_bytes()) == manifest['files']['tests/ast/' + name]
        else:
            for name in subprocess.check_output(['git', 'ls-files', '-z'], cwd=source).decode().split('\0'):
                if not name.startswith(('src/', 'snes/', 'third_party/', 'assets/', 'other/')):
                    continue
                if not (source / name).is_file():
                    continue
                target = src / name
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(source / name, target)
        inc = t / 'include'; inc.mkdir()
        (inc / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
        with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
            for week in range(5):
                name = next(n for n in z.namelist() if f'Dai-{week}-wa' in n and n.endswith('.bs')) if week else next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc'))
                data = z.read(name)
                assert hashlib.sha256(data).hexdigest() == hashes[f'original_w{week}' if week else 'us']
                path = t / f'original{week}.bs' if week else src / 'zelda3.sfc'
                path.write_bytes(data)
                if week:
                    name = next(n for n in z.namelist() if f'(Week {week})' in n and n.endswith('.sfc'))
                    data = z.read(name)
                    assert hashlib.sha256(data).hexdigest() == hashes[f'supplement_w{week}']
                    (t / f'supplement{week}.sfc').write_bytes(data)
        subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, check=True, stdout=subprocess.DEVNULL)
        common = ['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT', '-UNDEBUG']
        units = [str(p.relative_to(src)) for p in sorted((src / 'src').glob('*.c')) if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
        units += [str(p.relative_to(src)) for p in sorted((src / 'snes').glob('*.c'))]
        units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
        def compile_unit(pair):
            index, unit = pair
            obj = t / f'{index}.o'
            subprocess.run(common + ['-c', unit, '-o', str(obj)], cwd=src, check=True)
            return str(obj)
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            objs = list(pool.map(compile_unit, enumerate(units)))
        def link(mode):
            exe = t / mode
            subprocess.run(common + ['-I' + str(here), str(here / 'original_dungeon_helper_active_probe.c')] + objs + ['-Wl,--gc-sections,--wrap=cart_read,--wrap=cart_write', '-lm', '-o', str(exe)], cwd=src, check=True)
            return exe
        executables = {mode: link(mode) for mode in ('helper',)}
        def run_case(case):
            week, mode = case
            cmd = [str(executables[mode]), str(t / f'original{week}.bs'), str(src / 'zelda3_assets.dat'), str(week)]
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=480)
            (out / f'week{week}-{mode}.stdout').write_text(r.stdout)
            (out / f'week{week}-{mode}.stderr').write_text(r.stderr)
            r.check_returncode()
            assert r.stdout.splitlines() == [
                f'week={week} cases=32768 kept=32768 removed=0 steps=205146208',
                'open=800 capped=224 quotes=4096 paid=1280 refused=768 declined=2048'] and not r.stderr
            return r.stdout.strip()
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            for line in pool.map(run_case, [(w,m) for w in range(1,5) for m in ('helper',)]):
                print(line, flush=True)
        route = t / 'helper-route'
        subprocess.run(common + ['-DAST_EYEGORE_PROGRESSION', '-DAST_HELPER_PROGRESSION', '-I' + str(here), str(here / 'original_basement_progression_probe.c')] + objs + ['-Wl,--gc-sections,--wrap=ppu_read,--wrap=cart_read,--wrap=cart_write', '-lm', '-o', str(route)], cwd=src, check=True)
        r = subprocess.run([str(route), str(t / 'original1.bs'), str(src / 'zelda3_assets.dat'), '1', str(t / 'supplement1.sfc')], capture_output=True, text=True, timeout=480)
        (out / 'helper-route.stdout').write_text(r.stdout)
        (out / 'helper-route.stderr').write_text(r.stderr)
        r.check_returncode()
        rows = list(csv.DictReader(r.stdout.splitlines()))
        assert len(rows) == 25966
        assert all(int(row['frame']) == i and row['ref_pc'] == '808088' and row['native_x'] == row['reference_x'] and row['native_y'] == row['reference_y'] and all(row[k] == '0' for k in ('wram_outside_scratch', 'player_oam_scratch', 'sram', 'vram', 'cgram', 'oam')) for i, row in enumerate(rows, 1))
        assert r.stderr.splitlines() == ['HELPER_FINAL,25966,25193,25193,25201,25560,168091713', 'EYEGORE_FINAL,25966,23872,23919,24997,25115,168091713']
        print('helper-route: PASS, 25966 logical frames', flush=True)
        avatar = t / 'avatar-dma'
        subprocess.run(common + ['-I' + str(here), str(here / 'original_avatar_dma_probe.c')] + objs + ['-Wl,--gc-sections', '-lm', '-o', str(avatar)], cwd=src, check=True)
        for week in range(1, 5):
            r = subprocess.run([str(avatar), str(t / f'original{week}.bs'), str(src / 'zelda3_assets.dat'), str(week)], capture_output=True, text=True, timeout=120)
            (out / f'week{week}-avatar.stdout').write_text(r.stdout)
            (out / f'week{week}-avatar.stderr').write_text(r.stderr)
            r.check_returncode()
            assert r.stdout.strip() == f'week={week} pointer cases=606 odd=303 low_mirror=163' and not r.stderr
            print(r.stdout.strip(), flush=True)
        bow = t / 'bow-route'
        subprocess.run(common + ['-DAST_EYEGORE_PROGRESSION', '-DAST_HELPER_PROGRESSION', '-DAST_BOW_APPROACH_PROGRESSION', '-I' + str(here), str(here / 'original_basement_progression_probe.c')] + objs + ['-Wl,--gc-sections,--wrap=ppu_read,--wrap=cart_read,--wrap=cart_write', '-lm', '-o', str(bow)], cwd=src, check=True)
        r = subprocess.run([str(bow), str(t / 'original1.bs'), str(src / 'zelda3_assets.dat'), '1', str(t / 'supplement1.sfc')], capture_output=True, text=True, timeout=480)
        (out / 'bow-route.stdout').write_text(r.stdout)
        (out / 'bow-route.stderr').write_text(r.stderr)
        r.check_returncode()
        rows = list(csv.DictReader(r.stdout.splitlines()))
        assert len(rows) == 26424
        assert all(int(row['frame']) == i and row['ref_pc'] == '808088' and row['native_x'] == row['reference_x'] and row['native_y'] == row['reference_y'] and all(row[k] == '0' for k in ('wram_outside_scratch', 'player_oam_scratch', 'sram', 'vram', 'cgram', 'oam')) for i, row in enumerate(rows, 1))
        assert r.stderr.splitlines() == ['BOW_APPROACH_FINAL,26424,25622,25765,26035,26178,22,170816093', 'HELPER_FINAL,26424,25193,25193,25201,25560,170816093', 'EYEGORE_FINAL,26424,23872,23919,24997,25115,170816093']
        print('bow-route: PASS, 26424 logical frames', flush=True)
        clear = t / 'armos-clear'
        subprocess.run(common + ['-DAST_EYEGORE_PROGRESSION', '-DAST_HELPER_PROGRESSION',
                        '-DAST_BOW_APPROACH_PROGRESSION', '-DAST_ARMOS_CLEAR_PROGRESSION',
                        '-I' + str(here), str(here / 'original_basement_progression_probe.c')] + objs +
                       ['-Wl,--gc-sections,--wrap=ppu_read,--wrap=cart_read,--wrap=cart_write', '-lm', '-o', str(clear)], cwd=src, check=True)
        def run_clear(pack):
            label = 'armos-clear-' + ('pack' if pack else 'no-pack')
            r = subprocess.run([str(clear), str(t / 'original1.bs'), str(src / 'zelda3_assets.dat') if pack else '-',
                                '1', str(t / 'supplement1.sfc')], capture_output=True, text=True, timeout=480)
            (out / (label + '.stdout')).write_text(r.stdout)
            (out / (label + '.stderr')).write_text(r.stderr)
            r.check_returncode()
            rows = list(csv.DictReader(r.stdout.splitlines()))
            assert len(rows) == 32558
            assert all(int(row['frame']) == i and row['ref_pc'] == '808088' and row['native_x'] == row['reference_x'] and row['native_y'] == row['reference_y'] and all(row[k] == '0' for k in ('wram_outside_scratch', 'player_oam_scratch', 'sram', 'vram', 'cgram', 'oam')) for i, row in enumerate(rows, 1))
            assert r.stderr.splitlines() == [
                'ARMOS_CLEAR_FINAL,32558,27149,27280,27320,27424,31635,31862,31806,32065,32184,32259,32492,32500,1,217710482',
                'BOW_APPROACH_FINAL,32558,25622,25765,26035,26178,22,217710482',
                'HELPER_FINAL,32558,25193,25193,25201,25560,217710482',
                'EYEGORE_FINAL,32558,23872,23919,24997,25115,217710482']
            assert rows[-1]['module'] == '5' and rows[-1]['submodule'] == '0'
            print(label + ': PASS, 32558 logical frames', flush=True)
            return r.stdout, r.stderr
        with ThreadPoolExecutor(max_workers=min(2, args.jobs)) as pool:
            packed, unpacked = pool.map(run_clear, (True, False))
        assert packed == unpacked, 'Original route must not depend on an ALTTP asset pack'



if __name__ == '__main__':
    main()
