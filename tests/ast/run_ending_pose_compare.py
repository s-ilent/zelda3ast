#!/usr/bin/env python3
"""Compare original final-week pose routines using authenticated private ROMs."""
import hashlib
import json
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

here = Path(__file__).resolve().parent
source = here.parents[1]
corpus = Path(sys.argv[1]).resolve()
hashes = json.loads((here / 'input-hashes.json').read_text())
with tempfile.TemporaryDirectory() as tmp:
    t = Path(tmp)
    (t / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
    exe = t / 'ending_pose_probe'
    subprocess.run(['cc', '-O2', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I' + str(t), str(here / 'original_ending_pose_probe.c'), 'src/ending.c', 'src/player.c', 'src/misc.c', 'snes/cpu.c', '-Wl,--gc-sections', '-o', str(exe)], cwd=source, check=True)
    with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
        for w in range(1, 5):
            data = z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs')))
            assert hashlib.sha256(data).hexdigest() == hashes[f'original_w{w}']
            p = t / 'original.bs'
            p.write_bytes(data)
            print('week', w, flush=True)
            subprocess.run([str(exe), str(p)], check=True, timeout=120)
