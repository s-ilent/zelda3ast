#!/usr/bin/env python3
"""Original AST inventory operations and controller-driven equip/use."""
import concurrent.futures
import csv
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

here = Path(__file__).resolve().parent
root = here.parents[1]
corpus, out = map(lambda p: Path(p).resolve(), sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
hashes = json.loads((here / 'input-hashes.json').read_text())

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    src = work / 'zelda3'
    src.mkdir()
    for name in subprocess.check_output(['git', 'ls-files', '-z'], cwd=root).decode().split('\0'):
        if name.startswith(('src/', 'snes/', 'assets/', 'other/', 'third_party/')):
            target = src / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(root / name, target)
    inc = work / 'include'
    inc.mkdir()
    (inc / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
    with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
        def extract(pattern, suffix, key, dst):
            names = [n for n in z.namelist() if pattern in n and n.endswith(suffix)]
            assert len(names) == 1, names
            data = z.read(names[0])
            assert hashlib.sha256(data).hexdigest() == hashes[key]
            dst.write_bytes(data)
        extract('(U)', '.smc', 'us', src / 'zelda3.sfc')
        for w in range(1, 5):
            extract(f'Dai-{w}-wa', '.bs', f'original_w{w}', work / f'original{w}.bs')
            extract(f'(Week {w})', '.sfc', f'supplement_w{w}', work / f'supplement{w}.sfc')
    subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, check=True, stdout=subprocess.DEVNULL)
    flags = ['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I'+str(inc), '-DAST57_SCRATCH_AUDIT']
    units = [str(p.relative_to(src)) for p in sorted((src/'src').glob('*.c')) if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
    units += [str(p.relative_to(src)) for p in sorted((src/'snes').glob('*.c'))]
    units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
    def compile_unit(pair):
        i, unit = pair
        obj = work / f'unit{i}.o'
        subprocess.run(flags + ['-c', unit, '-o', str(obj)], cwd=src, check=True)
        return str(obj)
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        objs = list(pool.map(compile_unit, enumerate(units)))
    for name, probe, wraps in [('menu', 'original_inventory_menu_probe', []),
                               ('lifecycle', 'original_inventory_lifecycle_probe', []),
                               ('gameplay', 'original_overworld_properties_probe', ['-Wl,--wrap=cart_read,--wrap=cart_write'])]:
        subprocess.run(flags + [str(here/(probe+'.c'))] + objs + ['-Wl,--gc-sections'] + wraps + ['-lm', '-o', str(work/name)], cwd=src, check=True)
    def run(pair):
        kind, week = pair
        args = [str(work/kind), str(work/f'original{week}.bs'), str(src/'zelda3_assets.dat'), str(week)]
        if kind == 'gameplay':
            args += [str(work/f'supplement{week}.sfc'), '4']
        p = subprocess.run(args, capture_output=True, text=True, timeout=480)
        (out/f'{kind}-w{week}.stdout').write_text(p.stdout)
        (out/f'{kind}-w{week}.stderr').write_text(p.stderr)
        if p.returncode:
            print(p.stderr[-6000:], file=sys.stderr)
            p.check_returncode()
        if kind == 'menu':
            assert p.stdout.strip() == f'week={week} cases=23040 moved=6347 closed=1440 bottles=1103 submenus=4320 instructions=23295969'
        elif kind == 'lifecycle':
            assert p.stdout.strip() == f'week={week} calls=126526 clear=16 slide=464 choose=1024 close=7680 bottle_draw=10944 bottle=9216 erase=87552 init=16 restore=4608 sequences=64 dispatch=5006 uploads=1198 instructions=31971593'
        else:
            rows = list(csv.DictReader(p.stdout.splitlines()))
            assert len(rows) == (5943,5180,4865,2775)[week-1], (week, len(rows))
            assert all(all(r[k]=='0' for k in ('wram_outside_scratch','player_oam_scratch','sram','vram','cgram','oam')) and r['native_x']==r['reference_x'] and r['native_y']==r['reference_y'] and r['ref_pc']=='808088' for r in rows)
            assert sum(l.startswith('MENU_FINAL,') for l in p.stderr.splitlines()) == 7
            for identity in range(1,8):
                trace = [r for r in rows if int(r['identity'])==identity]
                assert trace[-1]['module']=='4' and trace[-1]['submodule']=='0'
            print(f'week={week} menu/use logical frames={len(rows)}', flush=True)
            return
        print(p.stdout.strip(), flush=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        list(pool.map(run, [(kind, w) for kind in ('menu', 'lifecycle', 'gameplay') for w in range(1,5)]))
    print('PASS: 92,160 menu, 506,104 lifecycle, 18,763 logical frames', flush=True)
