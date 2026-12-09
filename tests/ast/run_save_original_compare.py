#!/usr/bin/env python3
"""Original terminal-save bytes through the native host storage contract."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

if not __debug__:
    raise SystemExit('Assertions must be enabled')
if len(sys.argv) != 2:
    raise SystemExit('usage: run_save_original_compare.py PRIVATE_CORPUS')
here = Path(__file__).resolve().parent
root = here.parents[1]
corpus = Path(sys.argv[1]).resolve()
hashes = json.loads((here / 'input-hashes.json').read_text())
with tempfile.TemporaryDirectory() as tmp, zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
    t = Path(tmp)
    exe = t / 'ast-save-original-probe'
    subprocess.run(['cc', '-std=gnu11', '-O2', '-ffunction-sections', '-fdata-sections',
                    '-I.', '-iquote', 'src', 'tests/ast/ast_save_original_probe.c',
                    'snes/cpu.c', 'src/ast_save.c', '-Wl,--gc-sections', '-o', str(exe)],
                   cwd=root, check=True)
    for w in range(1, 5):
        data = z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs')))
        assert hashlib.sha256(data).hexdigest() == hashes[f'original_w{w}']
        p = t / 'original.bs'
        p.write_bytes(data)
        result = subprocess.run([str(exe), str(p), str(w), tmp],
                                check=True, capture_output=True, text=True, timeout=90)
        expected = f'week={w} sessions=14 original_commits=28 cpu_instructions=4194624'
        assert result.stdout.strip() == expected, result.stdout
        print(expected, flush=True)
        assert not (t / 'original-session.sram').exists()
    print('56 sessions, 112 original commits, 16778496 CPU instructions; exact 16KiB readback')
