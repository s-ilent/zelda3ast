#!/usr/bin/env python3
"""Compare original SPC timing components, using private ROM inputs."""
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
    exe = t / 'spc_timing_probe'
    sources = ['tests/ast/original_spc_timing_probe.c', 'snes/apu.c', 'snes/spc.c', 'snes/dsp.c']
    subprocess.run(['cc', '-O2', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src',
                    *sources, '-Wl,--gc-sections', '-o', str(exe)], cwd=root, check=True)
    for w in range(1, 5):
        rom = z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs')))
        assert hashlib.sha256(rom).hexdigest() == hashes[f'original_w{w}']
        p = t / 'original.bs'
        p.write_bytes(rom)
        r = subprocess.run([str(exe), str(p)], check=True, capture_output=True, text=True, timeout=120)
        assert 'stable port cases=262144 ' in r.stdout
        assert 'timer arithmetic=32768 ' in r.stdout
        assert 'footer_cases=61440 ' in r.stdout
        print('week', w, r.stdout, end='', flush=True)
