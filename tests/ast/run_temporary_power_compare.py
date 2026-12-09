#!/usr/bin/env python3
"""Verify original rental purchase, bookkeeping and expiry against authenticated private ROMs."""
import hashlib
import json
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

here = Path(__file__).resolve().parent
source = here.parents[1]
assert len(sys.argv) == 2
corpus = Path(sys.argv[1]).resolve()
probe = 'original_temporary_power_probe'
hashes = json.loads((here / 'input-hashes.json').read_text())
with tempfile.TemporaryDirectory() as tmp:
    t = Path(tmp)
    src = t / 'zelda3'
    src.mkdir()
    for directory in ('src', 'snes', 'third_party', 'assets', 'other'):
        shutil.copytree(source / directory, src / directory)
    with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
        us = z.read(next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc')))
        assert hashlib.sha256(us).hexdigest() == hashes['us']
        (src / 'zelda3.sfc').write_bytes(us)
        for w in range(1, 5):
            data = z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs')))
            assert hashlib.sha256(data).hexdigest() == hashes[f'original_w{w}']
            (t / f'original{w}.bs').write_bytes(data)
    subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, check=True, stdout=subprocess.DEVNULL)
    inc = t / 'include'
    inc.mkdir()
    (inc / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
    units = [str(p.relative_to(src)) for p in sorted((src / 'src').glob('*.c')) if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
    units += [str(p.relative_to(src)) for p in sorted((src / 'snes').glob('*.c'))]
    units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
    exe = t / probe
    wraps = ['-Wl,--gc-sections']
    subprocess.run(['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT', str(here / (probe + '.c')), *units, *wraps, '-lm', '-o', str(exe)], cwd=src, check=True)
    for w in range(1, 5):
        subprocess.run([str(exe), str(t / f'original{w}.bs'), str(src / 'zelda3_assets.dat'), str(w)], check=True, timeout=120)
