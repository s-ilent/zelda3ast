#!/usr/bin/env python3
"""Original AST attendant and real rental-shop purchase route."""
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
            for name in ('original_attendant_probe.c', 'original_rental_shop_route.c', 'run_attendant_compare.py'):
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
        exe = t / 'attendant'
        subprocess.run(common + [str(here / 'original_attendant_probe.c')] + objs + ['-Wl,--gc-sections', '-lm', '-o', str(exe)], cwd=src, check=True)
        def run_case(case):
            week, mode = case
            cmd = [str(exe), str(t / f'original{week}.bs'), str(src / 'zelda3_assets.dat'), str(week), mode]
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=480)
            (out / f'week{week}-{mode}.stdout').write_text(r.stdout)
            (out / f'week{week}-{mode}.stderr').write_text(r.stderr)
            r.check_returncode()
            expected = {
                'prep': f'week={week} prep_pc={(0xa60e,0xabbc,0xb300,0xadb4)[week-1]:04x} cases=4096 instructions=123904',
                'init': f'week={week} init_pc=8667 cases=4096 instructions=556032',
                'active': f'week={week} active=32768 hidden=8192 messages=1088 solicited=64 instructions=8010368',
            }[mode]
            assert r.stdout.strip() == expected and not r.stderr, (r.stdout, r.stderr)
            return r.stdout.strip()
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            for line in pool.map(run_case, ((w, m) for w in range(1,5) for m in ('prep','init','active'))):
                print(line, flush=True)

        route = t / 'rental_shop_route'
        subprocess.run(common + [str(here / 'original_rental_shop_route.c')] + objs +
                       ['-Wl,--gc-sections,--wrap=ppu_read,--wrap=cart_read,--wrap=cart_write', '-lm', '-o', str(route)], cwd=src, check=True)
        r = subprocess.run([str(route), str(t / 'original1.bs'), str(src / 'zelda3_assets.dat'), '1', str(t / 'supplement1.sfc')], capture_output=True, text=True, timeout=480)
        (out / 'rental-route.stdout').write_text(r.stdout)
        (out / 'rental-route.stderr').write_text(r.stderr)
        r.check_returncode()
        assert r.stderr.splitlines() == [f'RENTAL_ROUTE_PASS 1 {i}' for i in range(1,8)]
        rows = list(csv.DictReader(r.stdout.splitlines()))
        assert [(int(x['week']), int(x['identity']), int(x['frame'])) for x in rows] == [(1,i,f) for i in range(1,8) for f in range(1,479)]
        assert all(int(x['steps']) > 0 and all(int(x[k])==0 for k in ('wram_outside_scratch','player_oam_scratch','sram','vram','cgram','oam')) for x in rows)
        for i in range(1,8):
            a = {int(x['frame']):x for x in rows if int(x['identity'])==i}
            assert a[118]['module']=='10' and a[118]['message_index']=='42'
            assert a[303]['module']=='10' and a[303]['message_index']=='44'
            assert a[352]['module']=='3' and a[478]['module']=='4'
        print(f'week=1 avatars=7 purchases=7 reservations=7 exit_boundaries=7 matched_frames={len(rows)} instructions={sum(int(x["steps"]) for x in rows)}', flush=True)


if __name__ == '__main__':
    main()
