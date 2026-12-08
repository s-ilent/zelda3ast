#!/usr/bin/env python3
"""Private differential receipt-update boundary tests; not the full gate."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

here = Path(__file__).resolve().parent
root = here.parents[1]
corpus = Path(sys.argv[1]).resolve()
hashes = json.loads((here / 'input-hashes.json').read_text())
with tempfile.TemporaryDirectory() as tmp, zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
    work = Path(tmp)
    probe = work / 'probe'
    subprocess.run(['cc', '-O2', '-I.', 'snes/cpu.c', str(here / 'original_receipt_lifecycle_probe.c'),
                    '-o', str(probe)], cwd=root, check=True)
    for week in range(1, 5):
        names = [n for n in z.namelist() if f'Dai-{week}-wa' in n and n.endswith('.bs')]
        assert len(names) == 1
        rom = z.read(names[0])
        assert hashlib.sha256(rom).hexdigest() == hashes[f'original_w{week}']
        path = work / 'original.bs'
        path.write_bytes(rom)
        result = subprocess.run([str(probe), str(path), str(week)], check=True, capture_output=True, text=True, timeout=120)
        fields = dict(pair.split('=') for pair in result.stdout.split())
        assert int(fields['week']) == week and int(fields['cases']) == 422400
        assert int(fields['completion']) == 179200 and int(fields['credit']) == 3200
        print(result.stdout, end='', flush=True)
