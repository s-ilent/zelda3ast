#!/usr/bin/env python3
"""Original scheduler using the real native engine and explicit hardware fixtures."""
import argparse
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

from run_export_gate import copy_verified, git_hash, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('corpus', type=Path)
    parser.add_argument('--manifest', type=Path, help='authenticated source export')
    parser.add_argument('--jobs', type=int, default=4)
    args = parser.parse_args()
    require(__debug__ and args.jobs > 0, 'Assertions and positive jobs required')
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    here = Path(__file__).resolve().parent
    root = here.parents[1]
    hashes = json.loads((here / 'input-hashes.json').read_text())
    with tempfile.TemporaryDirectory() as tmp, zipfile.ZipFile(args.corpus / 'AST-PC-Corpus.zip') as z:
        t = Path(tmp)
        src = t / 'zelda3'
        src.mkdir()
        if args.manifest:
            manifest = json.loads(args.manifest.read_text())
            copy_verified(root, src, t / 'gate-tests', manifest, {})
            for name in ('original_event_scheduler_probe.c', 'run_event_scheduler_compare.py', 'compare_probe.c'):
                require(git_hash('blob', (here / name).read_bytes()) == manifest['files']['tests/ast/' + name], 'Probe/runner blob differs: ' + name)
        else:
            for directory in ('src', 'snes', 'third_party', 'assets', 'other'):
                shutil.copytree(root / directory, src / directory)
        us = z.read(next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc')))
        require(hashlib.sha256(us).hexdigest() == hashes['us'], 'US ROM identity differs')
        (src / 'zelda3.sfc').write_bytes(us)
        subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, check=True, stdout=subprocess.DEVNULL)
        inc = t / 'include'; inc.mkdir()
        (inc / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
        flags = ['cc', '-O1', '-UNDEBUG', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT']
        units = [str(p.relative_to(src)) for p in sorted((src / 'src').glob('*.c')) if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
        units += [str(p.relative_to(src)) for p in sorted((src / 'snes').glob('*.c'))]
        units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
        def compile_unit(pair):
            i, unit = pair
            obj = t / f'unit{i}.o'
            subprocess.run(flags + ['-c', unit, '-o', str(obj)], cwd=src, check=True)
            return str(obj)
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            objects = list(pool.map(compile_unit, enumerate(units)))
        exe = t / 'event_probe'
        subprocess.run(flags + [str(here / 'original_event_scheduler_probe.c'), *objects, '-Wl,--gc-sections,--wrap=snes_cpuRead,--wrap=snes_cpuWrite,--wrap=HookedFunctionRts', '-lm', '-o', str(exe)], cwd=src, check=True)
        for week in range(1, 5):
            rom = z.read(next(n for n in z.namelist() if f'Dai-{week}-wa' in n and n.endswith('.bs')))
            require(hashlib.sha256(rom).hexdigest() == hashes[f'original_w{week}'], 'Original ROM identity differs')
            (t / f'original{week}.bs').write_bytes(rom)
        def run(week):
            r = subprocess.run([str(exe), str(t / f'original{week}.bs'), str(src / 'zelda3_assets.dat'), str(week)], capture_output=True, text=True, timeout=480)
            if r.returncode or r.stderr:
                print(r.stderr, file=sys.stderr, end='')
            r.check_returncode()
            require(not r.stderr, 'Unexpected scheduler diagnostic')
            return r.stdout
        with ThreadPoolExecutor(max_workers=min(args.jobs, 4)) as pool:
            for week, stdout in enumerate(pool.map(run, range(1, 5)), 1):
                print('week', week, '\n' + stdout, end='', flush=True)


if __name__ == '__main__':
    main()
