#!/usr/bin/env python3
"""Original Week 1 controller-only basement progression from warm entrance fixture."""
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
    parser.add_argument('--without-base-assets', action='store_true', help='do not extract or install the ALTTP asset pack')
    parser.add_argument('--progression', choices=('basement', 'helper', 'bow'), default='basement',
                        help='select an existing frozen controller route and milestone contract')
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--first-tablet', action='store_true', help='continue through first boss, tablet and return preparation')
    parser.add_argument('--outdoor-finalizer', action='store_true', help='Audit the outdoor finalizer across all four originals')
    args = parser.parse_args()
    assert not (args.first_tablet and args.outdoor_finalizer)
    assert args.progression == 'basement' or not (args.first_tablet or args.outdoor_finalizer)
    assert not (args.outdoor_finalizer and args.without_base_assets)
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
            names = ['original_basement_progression_probe.c', 'run_basement_progression_compare.py', 'compare_probe.c', 'input-hashes.json']
            if args.outdoor_finalizer:
                names.append('original_overworld_finalize_probe.c')
            for name in names:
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
            for week in (range(5) if args.outdoor_finalizer else ([1] if args.without_base_assets else range(2))):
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
        if not args.without_base_assets:
            subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, check=True, stdout=subprocess.DEVNULL)
        else:
            assert not (src / 'zelda3_assets.dat').exists() and not (src / 'zelda3.sfc').exists()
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
        if args.outdoor_finalizer:
            finalizer = t / 'outdoor-finalizer'
            subprocess.run(common + ['-I' + str(here), str(here / 'original_overworld_finalize_probe.c')] + objs + ['-Wl,--gc-sections,--wrap=cart_read,--wrap=cart_write', '-lm', '-o', str(finalizer)], cwd=src, check=True)
            for week in range(1, 5):
                p = subprocess.run([str(finalizer), str(t / f'original{week}.bs'), str(src / 'zelda3_assets.dat'), str(week), str(t / f'supplement{week}.sfc')], capture_output=True, text=True, timeout=480)
                (out / f'outdoor-finalizer-w{week}.stdout').write_text(p.stdout)
                (out / f'outdoor-finalizer-w{week}.stderr').write_text(p.stderr)
                p.check_returncode()
                fields = dict(pair.split('=') for pair in p.stdout.split())
                assert int(fields['week']) == week and int(fields['finalizers']) == 10240 and int(fields['transformed']) == 2560 and int(fields['instructions']) > 0
            print('outdoor-finalizer: PASS, 40960 comparisons (10240 transformed)', flush=True)
            return
        route = t / 'basement-route'
        flags = []
        if args.first_tablet or args.progression in ('helper', 'bow'):
            flags += ['-DAST_EYEGORE_PROGRESSION', '-DAST_HELPER_PROGRESSION']
        if args.first_tablet or args.progression == 'bow':
            flags.append('-DAST_BOW_APPROACH_PROGRESSION')
        if args.first_tablet:
            flags.append('-DAST_FIRST_TABLET_PROGRESSION')
        subprocess.run(common + flags + ['-I' + str(here), str(here / 'original_basement_progression_probe.c')] + objs + ['-Wl,--gc-sections,--wrap=ppu_read,--wrap=cart_read,--wrap=cart_write', '-lm', '-o', str(route)], cwd=src, check=True)
        r = subprocess.run([str(route), str(t / 'original1.bs'), '-' if args.without_base_assets else str(src / 'zelda3_assets.dat'), '1', str(t / 'supplement1.sfc')], capture_output=True, text=True, timeout=480)
        (out / 'basement-route.stdout').write_text(r.stdout)
        (out / 'basement-route.stderr').write_text(r.stderr)
        r.check_returncode()
        rows = list(csv.DictReader(r.stdout.splitlines()))
        frames = 31462 if args.first_tablet else {'basement': 22420, 'helper': 25966, 'bow': 26424}[args.progression]
        assert len(rows) == frames
        assert all(int(row['frame']) == i and row['ref_pc'] == '808088' and row['native_x'] == row['reference_x'] and row['native_y'] == row['reference_y'] and all(row[k] == '0' for k in ('wram_outside_scratch', 'player_oam_scratch', 'sram', 'vram', 'cgram', 'oam')) for i, row in enumerate(rows, 1))
        if args.first_tablet:
            assert rows[-1]['module'] == '4' and rows[-1]['submodule'] == '0'
            assert r.stderr.splitlines() == [
                'FIRST_TABLET_FINAL,31462,26978,28061,28095,28475,28581,29387,29538,29559,29835,28907,28682,29870,30144,30145,30978,31266,31266,203208525',
                'BOW_APPROACH_FINAL,31462,25622,25765,26035,26178,22,203208525',
                'HELPER_FINAL,31462,25193,25193,25201,25560,203208525',
                'EYEGORE_FINAL,31462,23872,23919,24997,25115,203208525']
            assert sum(int(row['steps']) for row in rows) == 203208525
            print('first-tablet: PASS, 31462 logical frames', flush=True)
            return
        # Preserve the existing milestones from the corresponding frozen route.
        if args.progression == 'basement':
            summary = r.stderr.strip().split(',')
            assert len(summary) == 9 and summary[0] == 'BASEMENT_FINAL'
            assert list(map(int, summary[1:8])) == [22420, 7951, 10674, 16682, 21502, 22296, 2]
            assert int(summary[8]) > 0
        elif args.progression == 'helper':
            assert r.stderr.splitlines() == [
                'HELPER_FINAL,25966,25193,25193,25201,25560,168091713',
                'EYEGORE_FINAL,25966,23872,23919,24997,25115,168091713']
        else:
            assert r.stderr.splitlines() == [
                'BOW_APPROACH_FINAL,26424,25622,25765,26035,26178,22,170816093',
                'HELPER_FINAL,26424,25193,25193,25201,25560,170816093',
                'EYEGORE_FINAL,26424,23872,23919,24997,25115,170816093']
        print(f'{args.progression}-route: PASS, {frames} logical frames', flush=True)



if __name__ == '__main__':
    main()
