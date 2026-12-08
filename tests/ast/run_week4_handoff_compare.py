#!/usr/bin/env python3
"""Compare original final-episode elder spawn and delayed save handoff."""
import hashlib, json, shutil, subprocess, sys, tempfile, zipfile
from pathlib import Path

if not __debug__:
    raise SystemExit('Assertions must be enabled')
if len(sys.argv) != 3:
    raise SystemExit('usage: run_week4_handoff_compare.py PRIVATE_CORPUS PRIVATE_RESULTS')
here = Path(__file__).resolve().parent
source = here.parents[1]
corpus, out = (Path(p).resolve() for p in sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
hashes = json.loads((here / 'input-hashes.json').read_text())

def verified(data, key):
    assert hashlib.sha256(data).hexdigest() == hashes[key], key
    return data

with tempfile.TemporaryDirectory() as tmp:
    t = Path(tmp)
    src = t / 'zelda3'
    src.mkdir()
    tracked = subprocess.check_output(['git', 'ls-files', '-z'], cwd=source).decode().split('\0')
    for name in tracked:
        if not name.startswith(('src/', 'snes/', 'third_party/', 'assets/', 'other/')):
            continue
        p = source / name
        if p.is_file():
            target = src / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(p, target)
    inc = t / 'include'
    inc.mkdir()
    (inc / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
    with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
        (src / 'zelda3.sfc').write_bytes(verified(z.read(next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc'))), 'us'))
        for w in range(1, 5):
            (t / f'original{w}.rom').write_bytes(verified(z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs'))), f'original_w{w}'))
    subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, check=True, stdout=subprocess.DEVNULL)
    units = [str(p.relative_to(src)) for p in sorted((src / 'src').glob('*.c')) if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
    units += [str(p.relative_to(src)) for p in sorted((src / 'snes').glob('*.c'))]
    units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
    exe = t / 'week4_handoff_probe'
    subprocess.run(['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT', str(here / 'original_week4_handoff_probe.c'), *units, '-Wl,--gc-sections,--wrap=cart_read,--wrap=cart_write', '-lm', '-o', str(exe)], cwd=src, check=True)
    rows = []
    for w in range(1, 5):
        result = subprocess.run([str(exe), str(t / f'original{w}.rom'), str(src / 'zelda3_assets.dat'), str(w)], check=True, text=True, stdout=subprocess.PIPE, timeout=120)
        line = result.stdout.strip()
        fields = line.split(',')
        assert len(fields) == 7 and fields[:3] == ['elder-handoff', str(w), '7936'], line
        assert fields[4:] == ['1920', '128', '320'], line
        rows.append(line)
        print(line, flush=True)
    (out / 'week4-handoff-comparison.csv').write_text('operation,rom_week,cases,original_instructions,spawns,full_slot_aliases,commits\n' + '\n'.join(rows) + '\n')
