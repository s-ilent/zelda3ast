#!/usr/bin/env python3
"""Original AST Week 1 entrance $03 / room $22 entry, actor $C5 preparation and 140 idle logical frames."""
import argparse, os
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('corpus', type=Path)
    parser.add_argument('results', type=Path)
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
        src = t / 'zelda3'
        src.mkdir()
        for name in subprocess.check_output(['git', 'ls-files', '-z'], cwd=source).decode().split('\0'):
            if not name.startswith(('src/', 'snes/', 'third_party/', 'assets/', 'other/')):
                continue
            if not (source / name).is_file():
                continue
            target = src / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source / name, target)
        inc = t / 'include'
        inc.mkdir()
        (inc / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
        with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
            us = z.read(next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc')))
            assert hashlib.sha256(us).hexdigest() == hashes['us']
            (src / 'zelda3.sfc').write_bytes(us)
            for week in range(1, 5):
                name = next(n for n in z.namelist() if f'Dai-{week}-wa' in n and n.endswith('.bs'))
                data = z.read(name)
                assert hashlib.sha256(data).hexdigest() == hashes[f'original_w{week}']
                (t / f'original{week}.bs').write_bytes(data)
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
        exe = t / 'room22'
        subprocess.run(common + ['-I' + str(here), str(here / 'original_room22_probe.c')] + objs +
                       ['-Wl,--gc-sections', '-Wl,--wrap=cart_read,--wrap=cart_write,--wrap=ppu_read', '-lm', '-o', str(exe)], cwd=src, check=True)

        def run_case(week):
            r = subprocess.run([str(exe), str(t / f'original{week}.bs'), str(src / 'zelda3_assets.dat'),
                                str(week), str(t / f'supplement{week}.sfc'), 'no-source'],
                               capture_output=True, text=True, timeout=600)
            (out / f'week{week}.stdout').write_text(r.stdout)
            (out / f'week{week}.stderr').write_text(r.stderr)
            r.check_returncode()
            rows = [line.split(',') for line in r.stdout.strip().splitlines()[1:]]
            assert len(rows) == 140, (week, len(rows))
            # columns: week,id,fixture,frame,steps,raw,out,extra,sram,vram,cgram,oam,...
            for row in rows:
                assert row[6] == '0' and row[8] == '0' and row[9] == '0' and row[10] == '0' and row[11] == '0', (week, row[:12])
            final = [l for l in r.stderr.splitlines() if l.startswith('ROOM22_FINAL,')]
            assert len(final) == 1, (week, final)
            fields = final[0].split(',')
            assert fields[1] == str(week) and fields[2] == '1' and fields[3] == '140', final
            keys = [l for l in r.stderr.splitlines() if l.startswith('KEYS_FINAL,')]
            assert keys == ['KEYS_FINAL,256,0'], (week, keys)
            return f'week={week} room22_frames={len(rows)} c5_actors={fields[2]} non_scratch_wram=0'

        # The warm-save fixture is authenticated for Week 1 only (the probe asserts it).
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            for line in pool.map(run_case, [1]):
                print(line, flush=True)


if __name__ == '__main__':
    main()
