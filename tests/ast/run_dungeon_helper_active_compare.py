#!/usr/bin/env python3
"""Original AST D3 indoor helper active states differential."""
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
            for name in ('original_dungeon_helper_active_probe.c', 'run_dungeon_helper_active_compare.py', 'compare_probe.c'):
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
        def link(mode):
            exe = t / mode
            subprocess.run(common + ['-I' + str(here), str(here / 'original_dungeon_helper_active_probe.c')] + objs + ['-Wl,--gc-sections,--wrap=cart_read,--wrap=cart_write', '-lm', '-o', str(exe)], cwd=src, check=True)
            return exe
        executables = {mode: link(mode) for mode in ('helper',)}
        expected = {1: 'week=1 cases=131072 offer=192 paid=9216 refused=3072 declined=12288 maxed=320 instructions=1435481760', 2: 'week=2 cases=131072 offer=384 paid=9216 refused=3072 declined=12288 maxed=128 instructions=1435483104', 3: 'week=3 cases=131072 offer=448 paid=9216 refused=3072 declined=12288 maxed=64 instructions=1435483552', 4: 'week=4 cases=131072 offer=480 paid=9216 refused=3072 declined=12288 maxed=32 instructions=1435508352'}
        def run_case(case):
            week, mode = case
            cmd = [str(executables[mode]), str(t / f'original{week}.bs'), str(src / 'zelda3_assets.dat'), str(week)]
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=900)
            (out / f'week{week}-{mode}.stdout').write_text(r.stdout)
            (out / f'week{week}-{mode}.stderr').write_text(r.stderr)
            r.check_returncode()
            assert r.stdout.strip() == expected[week] and not r.stderr
            return r.stdout.strip()
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            for line in pool.map(run_case, [(w,m) for w in range(1,5) for m in ('helper',)]):
                print(line, flush=True)


if __name__ == '__main__':
    main()
