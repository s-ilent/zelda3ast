#!/usr/bin/env python3
"""Verify the relocated 49-byte intro routine across original and restored ROMs."""
import csv, hashlib, json, sys, zipfile
from pathlib import Path
here=Path(__file__).resolve().parent
root=Path(sys.argv[1]); hashes=json.loads((here/'input-hashes.json').read_text())
sha=lambda b:hashlib.sha256(b).hexdigest()
sig=bytes.fromhex('a9028d0121648a9cb60a9cb80a64c864c964ca64cb')
expected='d27ed8af4b7f7365965dc6d2d8b42e72262d7287fc46ed767e61dd974b078319'
writer=csv.writer(sys.stdout,lineterminator='\n');writer.writerow(['version','routine_address','routine_sha256','next_submodule_address','tilemap_clear_address'])
with zipfile.ZipFile(root/'AST-PC-Corpus.zip') as z:
    for week in range(1,5):
        name=next(n for n in z.namelist() if f'Dai-{week}-wa' in n)
        with zipfile.ZipFile(root/f'ast{week}.zip') as r:
            restored=r.read(next(n for n in r.namelist() if n.endswith('.smc')))
        for kind,raw in [('original',z.read(name)),('restored',restored)]:
            b=raw[len(raw)%32768:];key=f'{kind}_w{week}';assert sha(b)==hashes[key]
            i=[0x64eb5,0x65d59,0x6606f,0x666f0][week-1];assert b[i+4:i+4+len(sig)]==sig
            assert sha(b[i:i+49])==expected and b[i:i+4]==bytes.fromhex('22d08380')
            a=((i//32768+128)<<16)+0x8000+i%32768
            assert b[i+49:i+55]==bytes.fromhex('a9ff8d2801a9')
            writer.writerow([key,f'{a:06X}',expected,f'{a+49:06X}','8083D0'])
