#!/usr/bin/env python3
"""Original boss exit, pickup actors and receipt completion, with full engine build."""
import concurrent.futures
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

here = Path(__file__).resolve().parent
root = here.parents[1]
corpus, out = map(lambda p: Path(p).resolve(), sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
hashes = json.loads((here / 'input-hashes.json').read_text())

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    src = work / 'zelda3'
    src.mkdir()
    for name in subprocess.check_output(['git', 'ls-files', '-z'], cwd=root).decode().split('\0'):
        if name.startswith(('src/', 'snes/', 'assets/', 'other/', 'third_party/')):
            target = src / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(root / name, target)
    inc = work / 'include'
    inc.mkdir()
    (inc / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
    with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
        def extract(pattern, suffix, key, dst):
            names = [n for n in z.namelist() if pattern in n and n.endswith(suffix)]
            assert len(names) == 1, names
            data = z.read(names[0])
            assert hashlib.sha256(data).hexdigest() == hashes[key]
            dst.write_bytes(data)
        extract('(U)', '.smc', 'us', src / 'zelda3.sfc')
        for w in range(1, 5):
            extract(f'Dai-{w}-wa', '.bs', f'original_w{w}', work / f'original{w}.bs')
            extract(f'(Week {w})', '.sfc', f'supplement_w{w}', work / f'supplement{w}.sfc')
    subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, check=True, stdout=subprocess.DEVNULL)
    flags = ['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I'+str(inc), '-DAST57_SCRATCH_AUDIT']
    units = [str(p.relative_to(src)) for p in sorted((src/'src').glob('*.c')) if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
    units += [str(p.relative_to(src)) for p in sorted((src/'snes').glob('*.c'))]
    units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
    def compile_unit(pair):
        i, unit = pair
        obj = work / f'unit{i}.o'
        subprocess.run(flags + ['-c', unit, '-o', str(obj)], cwd=src, check=True)
        return str(obj)
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        objs = list(pool.map(compile_unit, enumerate(units)))
    wraps = ['cart_read', 'cart_write', 'snes_cpuRead', 'zelda_read_apui00', 'ZeldaAstCommitWorkingSave']
    probes = [('boss_exit', 'original_boss_exit_probe', []),
              ('heart_actor', 'original_heart_container_actor_probe', []),
              ('reward_source', 'original_receipt_caller_probe', []),
              ('receipt_tick', 'original_receipt_tick_probe', wraps)]
    for name, file, wrapped in probes:
        subprocess.run(flags + [str(here/(file+'.c'))] + objs + ['-Wl,--gc-sections', '-lm'] +
                       ['-Wl,--wrap='+w for w in wrapped] + ['-o', str(work/name)], cwd=src, check=True)
    def run(pair):
        kind, week = pair
        args = [str(work/('receipt_tick' if kind=='boss_tick' else kind)), str(work/f'original{week}.bs'), str(src/'zelda3_assets.dat'), str(week)]
        if kind=='boss_tick': args.append('boss')
        p = subprocess.run(args, capture_output=True, text=True, timeout=480)
        (out/f'{kind}-w{week}.stdout').write_text(p.stdout)
        (out/f'{kind}-w{week}.stderr').write_text(p.stderr)
        if p.returncode:
            print(p.stderr[-6000:], file=sys.stderr)
            p.check_returncode()
        fields = dict(x.split('=') for x in p.stdout.split())
        assert int(fields['week']) == week
        expected = {
            'boss_exit': dict(rooms=[2,3,5,6][week-1], cases=[3840,5760,9600,11520][week-1], special=[256,384,640,768][week-1], guards=4),
            'heart_actor': dict(cases=2048, receipts=512, prep=4096),
            'reward_source': dict(cases=6400, chests=[896,1328,1744,1888][week-1], denied=16, guards=3, heart_sources=512, npc_sources=512),
            'receipt_tick': dict(sequences=4880, ticks=229750, nested=20, nested_ticks=1010, saves=4860),
            'boss_tick': dict(sequences=1500, ticks=70250, nested=0, nested_ticks=0, saves=1480, messages=1140, apu_reads=150),
        }[kind]
        assert all(int(fields[k])==v for k,v in expected.items()), (kind,week,fields)
        print(kind,p.stdout.strip(), flush=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        list(pool.map(run, [(kind, w) for kind in ('boss_exit','heart_actor','reward_source','receipt_tick','boss_tick') for w in range(1,5)]))
    print('PASS: original boss exits, heart-container actors, reward sources, ordinary and boss receipt sequences', flush=True)
