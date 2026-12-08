#!/usr/bin/env python3
"""Compare active Stalfos/crystal switches, peg barriers and Y-button lamp mechanics."""
import hashlib, json, shutil, subprocess, sys, tempfile, zipfile
from pathlib import Path

here = Path(__file__).resolve().parent
source = here.parents[1]
corpus = Path(sys.argv[1]).resolve()
out = Path(sys.argv[2]).resolve()
out.mkdir(parents=True, exist_ok=True)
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
    roms = []
    supplements = []
    with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
        for week in range(5):
            if week:
                name = next(n for n in z.namelist() if f'Dai-{week}-wa' in n and n.endswith('.bs'))
            else:
                name = next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc'))
            data = z.read(name)
            assert hashlib.sha256(data).hexdigest() == hashes[f'original_w{week}' if week else 'us']
            path = t / f'original{week}.bs' if week else src / 'zelda3.sfc'
            path.write_bytes(data)
            roms.append(path)
            if week:
                name = next(n for n in z.namelist() if f'(Week {week})' in n and n.endswith('.sfc'))
                data = z.read(name)
                assert hashlib.sha256(data).hexdigest() == hashes[f'supplement_w{week}']
                path = t / f'supplement{week}.sfc'
                path.write_bytes(data)
                supplements.append(path)
    subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, check=True, stdout=subprocess.DEVNULL)
    common = ['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT']
    units = [str(p.relative_to(src)) for p in sorted((src / 'src').glob('*.c')) if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
    units += [str(p.relative_to(src)) for p in sorted((src / 'snes').glob('*.c'))]
    units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
    probes = [
        ('original_active_actor_probe', ['-Wl,--wrap=ppu_read'], 'active=10240 rng=1408 toggles=1024 leaps=512 bones=512 materialized=256 hits=1840 switch_hits=368 sword_hits=1584 contacts=80'),
        ('original_crystal_barrier_probe', [], 'peg_calls=512 uploads=96 changed=2048'),
        ('original_player_lamp_probe', [], 'cases=5120 flames=96 steps=264216'),
        ('original_lamp_effect_probe', [], 'brightness=8192 flame_calls=920'),
    ]
    objs = []
    for i, unit in enumerate(units):
        obj = t / f'unit{i}.o'
        subprocess.run(common + ['-c', unit, '-o', str(obj)], cwd=src, check=True)
        objs.append(str(obj))
    rows = []
    for name, flags, expected in probes:
        exe = t / name
        subprocess.run(common + [str(here / (name + '.c'))] + objs + ['-Wl,--gc-sections'] + flags + ['-lm', '-o', str(exe)], cwd=src, check=True)
        for week in range(1, 5):
            args = [str(exe), str(roms[week]), str(src / 'zelda3_assets.dat'), str(week)]
            result = subprocess.run(args, capture_output=True, text=True, timeout=480)
            if result.returncode:
                print(result.stderr[-8000:], file=sys.stderr)
                result.check_returncode()
            line = result.stdout.strip()
            assert line == f'week={week} {expected}', line
            rows.append(line)
            print(line, flush=True)
    (out / 'active-mechanics-summary.txt').write_text('\n'.join(rows) + '\n')
    print('PASS: 40,960 active actor, 2,048 peg, 20,480 Y-item, 32,768 brightness and 3,680 flame comparisons', flush=True)
