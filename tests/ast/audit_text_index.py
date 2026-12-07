#!/usr/bin/env python3
import csv,hashlib,sys,zipfile
from pathlib import Path
corpus=Path(sys.argv[1]);out=Path(sys.argv[2]);rows=[]
def o(a):return ((a>>16)&127)*32768+(a&32767)
def sha(b):return hashlib.sha256(b).hexdigest()
with zipfile.ZipFile(corpus/'AST-PC-Corpus.zip') as z:
 for w in range(1,5):
  orig=z.read(next(n for n in z.namelist() if f'Dai-{w}-' in n));orig=orig[len(orig)%32768:]
  with zipfile.ZipFile(corpus/f'ast{w}.zip') as zz:
   r=zz.read(next(n for n in zz.namelist() if n.endswith('.smc')));r=r[len(r)%32768:]
  for name,rom in [(f'original_w{w}',orig),(f'restored_w{w}',r)]:
   q=rom[o(0x8ea7b0):o(0x8ea7b0)+0x57];p=int.from_bytes(q[15:18],'little');table=rom[o(p):o(p)+2560];hook=int.from_bytes(rom[o(0x82816b):o(0x82816b)+3],'little');rows.append([name,sha(q),f'{p:06x}',sha(table),sum(b.bit_count() for b in table),f'{hook:06x}'])
assert len({tuple(r[1:5]) for r in rows})==1
assert all(r[-1]==('9cc097' if r[0].startswith('original') else 'a88000') for r in rows)
with out.open('w',newline='') as f:
 w=csv.writer(f);w.writerow(['version','routine_sha256','directory_address','directory_sha256','terminal_count','presentation_target']);w.writerows(rows)
