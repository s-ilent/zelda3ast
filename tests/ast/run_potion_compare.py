#!/usr/bin/env python3
"""Original Japanese bottle dispatcher, potion refill and controller-driven combat route."""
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
            for name in ('original_bottle_use_probe.c', 'original_room54_combat_probe.c', 'original_timed_potion_effect_probe.c', 'run_potion_compare.py', 'compare_probe.c'):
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
        common = ['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT']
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
        exe = t / 'bottle'
        subprocess.run(common + [str(here / 'original_bottle_use_probe.c')] + objs + ['-Wl,--gc-sections', '-lm', '-o', str(exe)], cwd=src, check=True)
        def run_week(week):
            cmd = [str(exe), str(t / f'original{week}.bs'), str(src / 'zelda3_assets.dat'), str(week)]
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=480)
            (out / f'week{week}.stdout').write_text(r.stdout)
            (out / f'week{week}.stderr').write_text(r.stderr)
            r.check_returncode()
            assert r.stdout.strip() == f'week={week} cases=16128 drinks=912 refused=816 guarded=0 steps=1799312 sequences=456 ticks=43056 refill_steps=26491832' and not r.stderr
            for kind in (6, 7, 8):
                g = subprocess.run(cmd + [str(kind)], capture_output=True, text=True, timeout=15)
                (out / f'week{week}-guard{kind}.stderr').write_text(g.stderr)
                message = 'Unsupported original AST bottled creature release'
                assert g.returncode != 0 and g.stderr.strip() == 'Die: ' + message
            return r.stdout.strip() + ' guards=3'
        with ThreadPoolExecutor(max_workers=min(args.jobs, 4)) as pool:
            for line in pool.map(run_week, range(1, 5)):
                print(line, flush=True)
        effect = t / 'timed_effect'
        subprocess.run(common + [str(here / 'original_timed_potion_effect_probe.c')] + objs + ['-Wl,--gc-sections', '-lm', '-o', str(effect)], cwd=src, check=True)
        def run_effect(week):
            r = subprocess.run([str(effect), str(t / f'original{week}.bs'), str(src / 'zelda3_assets.dat'), str(week)], capture_output=True, text=True, timeout=480)
            (out / f'week{week}-timed.stdout').write_text(r.stdout)
            (out / f'week{week}-timed.stderr').write_text(r.stderr)
            r.check_returncode()
            assert r.stdout.strip() == f'week={week} init=8192 effects=71680 closed=5120 failed_alloc=3072 paused=15360 emission_checks=1280 emissions=192 cpu=11019512' and not r.stderr
            return r.stdout.strip()
        with ThreadPoolExecutor(max_workers=min(args.jobs, 4)) as pool:
            for line in pool.map(run_effect, range(1, 5)):
                print(line, flush=True)
        route = t / 'room54'
        subprocess.run(common + [str(here / 'original_room54_combat_probe.c')] + objs + ['-Wl,--gc-sections,--wrap=ppu_read,--wrap=cart_read,--wrap=cart_write', '-lm', '-o', str(route)], cwd=src, check=True)
        for kind, resumed, health, magic, timer in ((3, 742, 80, 32, 0), (4, 758, 16, 128, 0), (5, 758, 80, 128, 0), (9, 758, 80, 128, 35811)):
            mode = f'potion-{kind}'
            r = subprocess.run([str(route), str(t/'original1.bs'), str(src/'zelda3_assets.dat'), '1', str(t/'supplement1.sfc'), mode], capture_output=True, text=True, timeout=480)
            (out / f'{mode}.stdout').write_text(r.stdout)
            (out / f'{mode}.stderr').write_text(r.stderr)
            r.check_returncode()
            rows = list(csv.DictReader(r.stdout.splitlines()))
            assert len(rows) == 850
            assert all(int(row['frame']) == i and row['ref_pc'] == '808088' and row['native_x'] == row['reference_x'] and row['native_y'] == row['reference_y'] and all(row[k] == '0' for k in ('wram_outside_scratch', 'sram', 'vram', 'cgram', 'oam')) for i, row in enumerate(rows, 1))
            assert f'POTION_FINAL,{kind},661,{resumed},821,{health},{magic},{timer}' in r.stderr.splitlines()
            assert f'REWARD_FINAL,{mode},3,3,6,2,0,0' in r.stderr.splitlines()
            print(f'{mode}: PASS, 850 logical frames', flush=True)
        mode = 'power-expiry'
        r = subprocess.run([str(route), str(t/'original1.bs'), str(src/'zelda3_assets.dat'), '1', str(t/'supplement1.sfc'), mode], capture_output=True, text=True, timeout=480)
        (out / f'{mode}.stdout').write_text(r.stdout)
        (out / f'{mode}.stderr').write_text(r.stderr)
        r.check_returncode()
        rows = list(csv.DictReader(r.stdout.splitlines()))
        assert len(rows) == 850
        assert all(int(row['frame']) == i and row['ref_pc'] == '808088' and row['native_x'] == row['reference_x'] and row['native_y'] == row['reference_y'] and all(row[k] == '0' for k in ('wram_outside_scratch', 'sram', 'vram', 'cgram', 'oam')) for i, row in enumerate(rows, 1))
        assert 'POWER_EXPIRY,20,512,517' in r.stderr.splitlines()
        assert f'REWARD_FINAL,{mode},3,3,6,2,0,0' in r.stderr.splitlines()
        print(f'{mode}: PASS, 850 logical frames', flush=True)


if __name__ == '__main__':
    main()
