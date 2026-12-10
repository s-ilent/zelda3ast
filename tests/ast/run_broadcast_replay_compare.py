#!/usr/bin/env python3
"""Validate the explicit replay source using the four original CPU clock routines."""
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
    exe = t / 'replay_probe'
    subprocess.run(['cc', '-O2', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src',
                    'tests/ast/original_broadcast_replay_probe.c', 'snes/cpu.c', 'src/ast_broadcast.c',
                    '-Wl,--gc-sections', '-o', str(exe)], cwd=root, check=True)
    for week in range(1, 5):
        rom = z.read(next(n for n in z.namelist() if f'Dai-{week}-wa' in n and n.endswith('.bs')))
        assert hashlib.sha256(rom).hexdigest() == hashes[f'original_w{week}']
        p = t / 'original.bs'
        p.write_bytes(rom)
        subprocess.run([str(exe), str(p), str(week)], check=True)
        negative = subprocess.run([str(exe), str(p), str(week), '--invalid-retune'],
                                  capture_output=True, text=True)
        assert negative.returncode != 0 and negative.stdout.strip() == 'invalid-retune fixture armed'

