#!/usr/bin/env python3
"""Discover original dungeon pots and compare lifting across all four episodes."""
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
    exe = t / 'pot_mechanic'
    subprocess.run(common + [str(here / 'original_pot_mechanic_probe.c')] + units + ['-Wl,--gc-sections', '-Wl,--wrap=cart_read', '-lm', '-o', str(exe)], cwd=src, check=True)
    expected = [
        (19, 163, 2608, 2588, 1284, 1304, 20, 796),
        (31, 193, 3088, 3088, 1544, 1544, 0, 1156),
        (39, 238, 3808, 3804, 1900, 1904, 4, 1378),
        (34, 150, 2400, 2388, 1188, 1200, 12, 896),
    ]
    rows = []
    for week in range(1, 5):
        result = subprocess.run([str(exe), str(roms[week]), str(src / 'zelda3_assets.dat'), str(week), str(supplements[week-1])], capture_output=True, text=True, timeout=480)
        if result.returncode:
            print(result.stderr[-8000:], file=sys.stderr)
            result.check_returncode()
        line = result.stdout.strip()
        values = dict(x.split('=') for x in line.split())
        assert int(values['week']) == week
        assert tuple(int(values[k]) for k in ('rooms', 'pots', 'selectors', 'cases', 'lifted', 'denied', 'other_actions', 'spawned')) == expected[week-1]
        rows.append(line)
        print(line, flush=True)
    (out / 'pot-mechanic-summary.txt').write_text('\n'.join(rows) + '\n')
    print('PASS: four original episodes', flush=True)
