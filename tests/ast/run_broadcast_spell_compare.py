#!/usr/bin/env python3
"""Original automatic medallions, independent component and connected Week 1 comparisons."""
import argparse
import hashlib
import json
import shutil
import subprocess
import sys
import tempfile
import zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

def validate(week, stdout):
    rows = stdout.splitlines()
    assert len(rows) == 50
    assert rows[0].startswith(f'week={week} player=512 steps=')
    assert int(rows[0].split('steps=')[1]) > 0
    expected = [(e, a, f, 159 if e else 360) for e in range(2) for a in range(6) for f in range(4)]
    assert [tuple(int(x.split('=')[1]) for x in row.split()) for row in rows[1:-1]] == expected
    assert int(rows[-1].split('=')[1]) > 0


def main():
    if not __debug__:
        raise SystemExit('Verification requires assertions; do not use -O.')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('corpus', type=Path)
    parser.add_argument('results', type=Path)
    parser.add_argument('--jobs', type=int, default=2)
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error('--jobs must be positive')
    here = Path(__file__).resolve().parent
    source = here.parents[1]
    out = args.results.resolve()
    if out.is_relative_to(source):
        parser.error('Private results must be outside the source checkout')
    out.mkdir(parents=True, exist_ok=True)
    if any(out.iterdir()):
        parser.error('Use a fresh results directory')
    hashes = json.loads((here / 'input-hashes.json').read_text())
    with tempfile.TemporaryDirectory() as tmp:
        t = Path(tmp)
        src = t / 'zelda3'
        src.mkdir()
        files = subprocess.check_output(['git', 'ls-files', '-z'], cwd=source).decode().split('\0')
        for name in files:
            if not name.startswith(('src/', 'snes/', 'third_party/', 'assets/', 'other/')):
                continue
            target = src / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source / name, target)
        with zipfile.ZipFile(args.corpus / 'AST-PC-Corpus.zip') as z:
            us = z.read(next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc')))
            assert hashlib.sha256(us).hexdigest() == hashes['us']
            (src / 'zelda3.sfc').write_bytes(us)
            for w in range(1, 5):
                data = z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs')))
                assert hashlib.sha256(data).hexdigest() == hashes[f'original_w{w}']
                (t / f'original{w}.bs').write_bytes(data)
            data = z.read(next(n for n in z.namelist() if '(Week 1)' in n and n.endswith('.sfc')))
            assert hashlib.sha256(data).hexdigest() == hashes['supplement_w1']
            (t / 'supplement1.sfc').write_bytes(data)
        subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, check=True, stdout=subprocess.DEVNULL)
        inc = t / 'include'
        inc.mkdir()
        (inc / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
        units = [str(p.relative_to(src)) for p in sorted((src / 'src').glob('*.c')) if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
        units += [str(p.relative_to(src)) for p in sorted((src / 'snes').glob('*.c'))]
        units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
        common = ['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I'+str(inc), '-DAST57_SCRATCH_AUDIT']
        objs = [str(t/f'unit{i}.o') for i in range(len(units))]
        def build(pair):
            unit, obj = pair
            subprocess.run(common+['-c', unit, '-o', obj], cwd=src, check=True)
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            list(pool.map(build, zip(units, objs)))
        def run(exe, label, args):
            r = subprocess.run([str(exe), *map(str, args)], capture_output=True, text=True, timeout=600)
            (out/f'{label}.stdout').write_text(r.stdout)
            (out/f'{label}.stderr').write_text(r.stderr)
            r.check_returncode()
            return r
        exe = t / 'spell'
        subprocess.run(common+[str(here/'original_broadcast_spell_probe.c')]+objs+['-Wl,--gc-sections','-Wl,--wrap=cart_read','-lm','-o',str(exe)], cwd=src, check=True)
        for week in range(1, 5):
            r = run(exe, f'week{week}', [t/f'original{week}.bs', src/'zelda3_assets.dat', week])
            validate(week, r.stdout)
            print(r.stdout, end='', flush=True)
        exe = t / 'connected'
        subprocess.run(common+[str(here/'original_room54_combat_probe.c')]+objs+['-Wl,--gc-sections','-Wl,--wrap=cart_read,--wrap=cart_write,--wrap=ppu_read','-lm','-o',str(exe)], cwd=src, check=True)
        import csv
        for mode, frames in [('broadcast-bombos',1010), ('broadcast-ether',810)]:
            r = run(exe, mode, [t/'original1.bs', src/'zelda3_assets.dat', 1, t/'supplement1.sfc', mode])
            rows = list(csv.DictReader(r.stdout.splitlines()))
            assert len(rows)==frames
            assert all(int(row[k])==0 for row in rows for k in ('wram_outside_scratch','sram','vram','cgram','oam'))
            assert f'BROADCAST_FINAL,{mode},{frames},' in r.stderr
            print(next(line for line in r.stderr.splitlines() if line.startswith('BROADCAST_FINAL,')), flush=True)
        exe = t / 'outdoor'
        subprocess.run(common+[str(here/'original_overworld_loading_reconcile_probe.c')]+objs+['-Wl,--gc-sections','-Wl,--wrap=cart_read,--wrap=cart_write','-lm','-o',str(exe)], cwd=src, check=True)
        for mode in ('broadcast-bombos','broadcast-ether'):
            r = run(exe, 'outdoor-'+mode, [t/'original1.bs', src/'zelda3_assets.dat', 1, t/'supplement1.sfc', mode])
            rows = [line.split(',') for line in r.stderr.splitlines() if line.startswith('EASTERN_PATH,')]
            assert len(rows)==1500
            assert f'OUTDOOR_BROADCAST_FINAL,{mode},1500,' in r.stderr
            print(next(line for line in r.stderr.splitlines() if line.startswith('OUTDOOR_BROADCAST_FINAL,')), flush=True)
    print('All automatic spell comparisons passed.', flush=True)


if __name__ == '__main__':
    main()
