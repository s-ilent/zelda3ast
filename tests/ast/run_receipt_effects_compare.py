#!/usr/bin/env python3
"""Private original-ROM receipt effects/graphics verification (not a merge gate)."""
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile


def main():
    root = Path(__file__).resolve().parents[2]
    corpus, out = (Path(arg).resolve() for arg in sys.argv[1:])
    out.mkdir(parents=True, exist_ok=True)
    manifest = json.loads((root / 'tests/ast/input-hashes.json').read_text())
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        source = work / 'zelda3'
        source.mkdir()
        files = subprocess.check_output(['git', 'ls-files', '-z'], cwd=root).decode().split('\0')
        for name in files:
            if name.startswith(('src/', 'snes/', 'assets/', 'third_party/', 'other/')) and (root / name).is_file():
                dst = source / name
                dst.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(root / name, dst)
        with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as archive:
            names = archive.namelist()
            us = archive.read(next(n for n in names if '(U)' in n and n.endswith('.smc')))
            assert hashlib.sha256(us).hexdigest() == manifest['us']
            (source / 'zelda3.sfc').write_bytes(us)
            for week in range(1, 5):
                data = archive.read(next(n for n in names if f'Dai-{week}-wa' in n and n.endswith('.bs')))
                assert hashlib.sha256(data).hexdigest() == manifest[f'original_w{week}']
                (work / f'original{week}.bs').write_bytes(data)
        subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=source,
                       stdout=subprocess.DEVNULL, check=True)
        include = work / 'include'
        include.mkdir()
        (include / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
        flags = ['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src',
                 '-I' + str(include), '-DAST57_SCRATCH_AUDIT']
        units = [str(p.relative_to(source)) for p in sorted((source / 'src').glob('*.c'))
                 if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
        units += [str(p.relative_to(source)) for p in sorted((source / 'snes').glob('*.c'))]
        units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
        def compile_unit(entry):
            i, unit = entry
            obj = work / f'unit{i}.o'
            subprocess.run(flags + ['-c', unit, '-o', str(obj)], cwd=source, check=True)
            return str(obj)
        with concurrent.futures.ThreadPoolExecutor(max_workers=min(os.cpu_count() or 1, 4)) as pool:
            objs = list(pool.map(compile_unit, enumerate(units)))
        probe = work / 'probe'
        subprocess.run(flags + [str(root / 'tests/ast/original_receipt_effects_probe.c')] + objs +
                       ['-Wl,--gc-sections', '-lm', '-o', str(probe)], cwd=source, check=True)
        for week in range(1, 5):
            result = subprocess.run([str(probe), str(work / f'original{week}.bs'),
                                     str(source / 'zelda3_assets.dat'), str(week)], capture_output=True,
                                    text=True, timeout=240)
            (out / f'week{week}.stdout').write_text(result.stdout)
            (out / f'week{week}.stderr').write_text(result.stderr)
            result.check_returncode()
            fields = dict(x.split('=') for x in result.stdout.strip().split())
            assert int(fields['week']) == week and int(fields['cases']) == 94080
            assert int(fields['graphics']) == 1600
            print(result.stdout.strip(), flush=True)


if __name__ == '__main__':
    main()
