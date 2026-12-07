#!/usr/bin/env python3
import csv, hashlib, sys, zipfile
from pathlib import Path
corpus=Path(sys.argv[1]);out=Path(sys.argv[2]);rows=[]
def o(a):return ((a>>16)&127)*32768+(a&32767)
def sha(b):return hashlib.sha256(b).hexdigest()
with zipfile.ZipFile(corpus/'AST-PC-Corpus.zip') as z:
 for w in range(1,5):
  b=z.read(next(n for n in z.namelist() if f'Dai-{w}-' in n));b=b[len(b)%32768:]
  with zipfile.ZipFile(corpus/f'ast{w}.zip') as zz:
   r=zz.read(next(n for n in zz.namelist() if n.endswith('.smc')));r=r[len(r)%32768:]
  for name,rom in [(f'original_w{w}',b),(f'restored_w{w}',r)]:
   code=rom[o(0x8e9ff3):o(0x8ea1d8)];packed=rom[o(0x8eb1d7):o(0x8ee9f8)];directory=rom[o(0x8ee9f8):o(0x8ee9f8)+2560]
   assert sum(v.bit_count() for v in directory)==len(packed)==14369
   rows.append([name,sha(code),sha(packed),sha(directory),len(packed),len(directory),512*44,512*32])
assert len({tuple(r[1:]) for r in rows})==1
with out.open('w',newline='') as f:
 w=csv.writer(f);w.writerow(['version','decoder_sha256','packed_sha256','directory_sha256','packed_bytes','directory_bytes','expanded_record_bytes','tile_output_bytes']);w.writerows(rows)
