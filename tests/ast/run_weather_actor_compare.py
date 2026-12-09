#!/usr/bin/env python3
"""Original weather NPC stress coverage; run privately from a Git checkout.

The mandatory world gate also runs the continuous route-chain probe. This
suite retains the exhaustive AST100–105 component fixtures separately.
"""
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

PROBES = {
    'npc': [('weather36', 98304), ('hidden36', 8192)],
    'departure': [('departure36', 32768)],
    'route': [('route_lifecycle36', 131072), ('alternate_hold36', 65536)],
    'route_step': [('route_expiry36', 180224), ('route_walk36', 212992)],
    'route_door': [('route_door36', 131072), ('route_door_upload36', 32)],
    'route_chain': [('route_chain36', 128)],
    'transition': [],  # complete original module $16

}


def validate(name, week, stdout):
    if name == 'transition':
        assert len(stdout.splitlines()) == 1
        fields = dict(field.split('=', 1) for field in stdout.split())
        assert set(fields) == {'week', 'fixtures', 'frames', 'uploads', 'instructions'}
        assert tuple(int(fields[k]) for k in ('week', 'fixtures', 'frames', 'uploads')) == (week, 384, 26880, 384)
        assert int(fields['instructions']) > 0
        return
    rows = [line.split(',') for line in stdout.splitlines()]
    if name == 'route_chain':
        assert len(rows) == 1 and len(rows[0]) == 7
        w, stage, legs, calls, steps, uploads, upload_steps = rows[0]
        assert (int(w), stage, int(legs), int(calls), int(uploads)) == (week, 'route_chain36', 128, 24672, 16)
        assert int(steps) > 0 and int(upload_steps) > 0
    else:
        assert all(len(row) == 4 for row in rows)
        assert [(stage, int(count)) for w, stage, count, steps in rows] == PROBES[name]
        assert all(int(w) == week and int(steps) > 0 for w, stage, count, steps in rows)


def main():
    if not __debug__:
        raise SystemExit('Verification requires assertions; do not use -O.')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('corpus', type=Path)
    parser.add_argument('results', type=Path)
    parser.add_argument('--jobs', type=int, default=2)
    parser.add_argument('--probe', choices=PROBES, action='append', help='Run selected probes only')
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
        for name in (args.probe or PROBES):
            exe = t / ('weather_'+name)
            subprocess.run(common+[str(here/f'original_weather_{name}_probe.c')]+objs+['-Wl,--gc-sections', '-lm', '-o', str(exe)], cwd=src, check=True)
            for week in range(1, 5):
                r = subprocess.run([str(exe), str(t/f'original{week}.bs'), str(src/'zelda3_assets.dat'), str(week)], capture_output=True, text=True, timeout=600)
                (out/f'{name}-w{week}.stdout').write_text(r.stdout)
                (out/f'{name}-w{week}.stderr').write_text(r.stderr)
                r.check_returncode()
                validate(name, week, r.stdout)
                print(r.stdout, end='', flush=True)
    print(f'All {4 * len(args.probe or PROBES)} weather stress probe runs passed.', flush=True)


if __name__ == '__main__':
    main()
