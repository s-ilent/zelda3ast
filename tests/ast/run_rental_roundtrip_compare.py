#!/usr/bin/env python3
"""Original AST dash initiation, east-edge map loading and rental roundtrip."""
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
from rental_roundtrip_route import rental_roundtrip_source, validate_rental_roundtrip
from full_gate_cases import MAP_CASES_PER_WEEK, validate_map_rows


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
            for name in ('original_dash_start_probe.c', 'rental_roundtrip_route.py', 'run_rental_roundtrip_compare.py', 'original_overworld_map_probe.c', 'original_overworld_loading_reconcile_probe.c'):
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
        common = ['cc', '-O1', '-UNDEBUG', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT']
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
        def link(name, path, wraps=False):
            exe=t/name
            flags=['-Wl,--gc-sections'] + (['-Wl,--wrap=ppu_read,--wrap=cart_read,--wrap=cart_write'] if wraps else [])
            subprocess.run(common + ['-I'+str(here),str(path)] + objs + flags + ['-lm','-o',str(exe)], cwd=src,check=True)
            return exe
        dash=link('dash',here/'original_dash_start_probe.c')
        east=link('east',here/'original_overworld_map_probe.c')
        route_source=t/'rental-route.c';route_source.write_text(rental_roundtrip_source((here/'original_overworld_loading_reconcile_probe.c').read_text()))
        route=link('route',route_source,True)
        def run_case(case):
            week,mode=case
            exe={'dash':dash,'east':east,'route':route}[mode]
            cmd=[str(exe),str(t/f'original{week}.bs'),str(src/'zelda3_assets.dat'),str(week)]
            if mode=='route':cmd += [str(t/f'supplement{week}.sfc'),'exploration']
            r=subprocess.run(cmd,capture_output=True,text=True,timeout=480)
            (out/f'week{week}-{mode}.stdout').write_text(r.stdout)
            (out/f'week{week}-{mode}.stderr').write_text(r.stderr)
            r.check_returncode()
            if mode=='dash':
                assert r.stdout.strip()==f'week={week} start=7680 release=7680 start_steps=47488 release_steps=443640' and not r.stderr
                return r.stdout.strip()
            if mode=='east':
                from collections import Counter
                rows=list(csv.DictReader(r.stdout.splitlines()))
                validate_map_rows(rows, week, f'east-map-w{week}')
                assert not r.stderr and len(rows)==MAP_CASES_PER_WEEK
                assert all(int(x['week'])==week and int(x['steps'])>0 and all(int(x[k])==0 for k in ('wram_outside_scratch','sram','vram','cgram','oam')) for x in rows)
                stages=Counter(x['stage'] for x in rows)
                assert stages==dict(spotlight=4608,screen=1024,screen_upload=1024,overlay=384,overlay_upload=384,chain_screen=384,chain_upload=384,one=128,event=128,four=128,tilemap=128,upload=128)
                for screen in range(7,48,8):
                    for stage,n in [('four',2),('tilemap',2),('upload',2),('screen',16),('screen_upload',16),('chain_screen',6),('chain_upload',6)]:
                        assert [int(x['fixture']) for x in rows if int(x['screen'])==screen and x['stage']==stage]==list(range(n))
                return f'week={week} map_stage_comparisons={len(rows)} new_east_edge_stages=300'
            return validate_rental_roundtrip(r.stderr)
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            for line in pool.map(run_case,[(w,m) for w in range(1,5) for m in ('dash','east')]+[(1,'route')]):
                print(line,flush=True)


if __name__ == '__main__':
    main()
