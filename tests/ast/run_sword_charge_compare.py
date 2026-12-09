#!/usr/bin/env python3
"""Original Japanese sword charge/control and auxiliary effect comparisons."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

from run_export_gate import copy_verified
from sword_charge_route import charge_source, validate_route


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('corpus', type=Path)
    parser.add_argument('results', type=Path)
    parser.add_argument('--manifest', type=Path, help='authenticated source export manifest instead of Git checkout')
    parser.add_argument('--jobs', type=int, default=4)
    args = parser.parse_args()
    assert __debug__ and args.jobs > 0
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
        if args.manifest:
            manifest = json.loads(args.manifest.read_text())
            copy_verified(source, src, t / 'gate-tests', manifest, {})
            for name in ('original_sword_charge_probe.c', 'run_sword_charge_compare.py', 'sword_charge_route.py'):
                data = (here / name).read_bytes()
                from run_export_gate import git_hash
                assert git_hash('blob', data) == manifest['files']['tests/ast/' + name]
        else:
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
        exe = t / 'sword_charge'
        subprocess.run(common + [str(here / 'original_sword_charge_probe.c')] + objs + ['-Wl,--gc-sections,--wrap=ppu_read', '-lm', '-o', str(exe)], cwd=src, check=True)
        route = t / 'charge_route.c'
        route_original = (t / 'gate-tests' / 'original_overworld_properties_probe.c') if args.manifest else here / 'original_overworld_properties_probe.c'
        route.write_text(charge_source(route_original.read_text()))
        route_exe = t / 'sword_charge_route'
        subprocess.run(common + ['-I' + str(here), str(route)] + objs + ['-Wl,--gc-sections,--wrap=ppu_read,--wrap=cart_read,--wrap=cart_write', '-lm', '-o', str(route_exe)], cwd=src, check=True)
        def run_week(week):
            r = subprocess.run([str(exe), str(t / f'original{week}.bs'), str(src / 'zelda3_assets.dat'), str(week)], capture_output=True, text=True, timeout=240)
            (out / f'week{week}.stdout').write_text(r.stdout)
            (out / f'week{week}.stderr').write_text(r.stderr)
            r.check_returncode()
            expected = f'week={week} hold=207360 effects=79424 full=1728 sparkle=77696 rng=6624 cancel=2880 release=2880 cpu=18323440'
            assert r.stdout.strip() == expected, r.stdout
            direct = r.stdout.strip()
            r = subprocess.run([str(route_exe), str(t / f'original{week}.bs'), str(src / 'zelda3_assets.dat'), str(week), str(t / f'supplement{week}.sfc'), '2'], capture_output=True, text=True, timeout=480)
            (out / f'route-week{week}.stdout').write_text(r.stdout)
            (out / f'route-week{week}.stderr').write_text(r.stderr)
            r.check_returncode()
            return direct + '\n' + validate_route(week, r.stdout, r.stderr)
        with ThreadPoolExecutor(max_workers=min(args.jobs, 4)) as pool:
            for line in pool.map(run_week, range(1, 5)):
                print(line, flush=True)


if __name__ == '__main__':
    main()
