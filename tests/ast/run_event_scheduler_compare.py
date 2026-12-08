#!/usr/bin/env python3
"""Original scheduler and native handlers; unsupported callbacks explicitly stubbed in traversal."""
import hashlib
import json
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

here = Path(__file__).resolve().parent
root = here.parents[1]
corpus = Path(sys.argv[1]).resolve()
hashes = json.loads((here / 'input-hashes.json').read_text())
if not __debug__:
    raise RuntimeError('verification requires assertions')
with tempfile.TemporaryDirectory() as tmp, zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
    t = Path(tmp)
    exe = t / 'event_probe'
    subprocess.run(['cc', '-O2', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src',
                    'tests/ast/original_event_scheduler_probe.c', 'snes/cpu.c', 'src/ast_broadcast.c', 'src/sprite.c', 'src/sprite_main.c', 'src/ancilla.c', 'src/player.c', 'src/misc.c', 'src/assets.c',
                    '-Wl,--gc-sections', '-o', str(exe)], cwd=root, check=True)
    for w in range(1, 5):
        rom = z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs')))
        assert hashlib.sha256(rom).hexdigest() == hashes[f'original_w{w}']
        p = t / 'original.bs'
        p.write_bytes(rom)
        r = subprocess.run([str(exe), str(p), str(w)], check=True, capture_output=True, text=True, timeout=120)
        print('week', w, '\n' + r.stdout, end='', flush=True)
