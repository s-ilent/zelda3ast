#!/usr/bin/env python3
"""Private original-ROM rendering/message consumer differential test."""
import concurrent.futures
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
    subprocess.run(['cc', '-O2', '-I.', 'snes/cpu.c', str(here / 'original_receipt_render_probe.c'),
                    '-o', str(probe)], cwd=root, check=True)
    for week in range(1, 5):
        names = [n for n in z.namelist() if f'Dai-{week}-wa' in n and n.endswith('.bs')]
        assert len(names) == 1
        rom = z.read(names[0])
        assert hashlib.sha256(rom).hexdigest() == hashes[f'original_w{week}']
        (work / f'original{week}.bs').write_bytes(rom)

    def run(week):
        result = subprocess.run([str(probe), str(work / f'original{week}.bs'), str(week)],
                                capture_output=True, text=True, timeout=180)
        if result.returncode:
            print(result.stderr, file=sys.stderr)
            result.check_returncode()
        fields = dict(pair.split('=') for pair in result.stdout.split())
        assert int(fields['week']) == week and int(fields['draw']) == 230400
        assert int(fields['messages']) == 138240 and int(fields['motion']) == 122880
        assert int(fields['coin']) == 307200
        return result.stdout

    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        for output in pool.map(run, range(1, 5)):
            print(output, end='', flush=True)
