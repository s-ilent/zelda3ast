#!/usr/bin/env python3
"""Audit original dispatch tables and the six additional world-load graphics packs."""
import csv, hashlib, sys, zipfile
from pathlib import Path
corpus, out = map(Path, sys.argv[1:3])
out.mkdir(parents=True, exist_ok=True)
def offset(a): return ((a >> 16) & 127) * 32768 + (a & 32767)
def pointer(b, bases, i): return sum(b[offset(a)+i] << (8*j) for j,a in enumerate(bases))
def h(b): return hashlib.sha256(b).hexdigest()
with zipfile.ZipFile(corpus/'AST-PC-Corpus.zip') as z:
    us=z.read(next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc')))
    originals=[z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs'))) for w in range(1,5)]
# The original main dispatcher has 24 entries. ALTTP has 28; indices 1–4
# (file operations) are absent in AST. Correspondence below is a candidate
# for future instruction/function audits, not an assertion of semantic parity.
with (out/'original-module-routing.csv').open('w',newline='') as f:
    wr=csv.writer(f);wr.writerow(['ast_module','week1_target','week2_target','week3_target','week4_target','candidate_alttp_module','alttp_target','status'])
    for i in range(24):
        ids=[pointer(b,(0x8080ee,0x808106,0x80811e),i) for b in originals]
        j=i+4 if i else 0
        u=pointer(us,(0x808061,0x80807d,0x808099),j)|0x800000
        wr.writerow([f'{i:02X}',*(f'{a:06X}' for a in ids),f'{j:02X}',f'{u:06X}','prefix verified' if i==1 else 'candidate only'])
with (out/'original-world-load-provenance.csv').open('w',newline='') as f:
    wr=csv.writer(f);wr.writerow(['week','kind','id','rom_address','source_bytes','decoded_bytes','sha256'])
    for w,b in enumerate(originals,1):
        assert len(b)==0x100000 and pointer(b,(0x8080ee,0x808106,0x80811e),1)==0x828186
        for name,a,n in [('sprite-gfx',0x80e21b,256),('sprite-palettes',0x80e31b,256),('tile-attributes',0x8ea8ed,384),('follower-indices',0x85fbe1,4),('module-prefix',0x828186,0x81e2-0x8186)]:
            d=b[offset(a):offset(a)+n];wr.writerow([w,name,'',f'{a:06X}',n,n,h(d)])
        for i in (94,105,106,107,100,89):
            a=pointer(b,(0x8e8231,0x8e8152,0x8e8073),i);p=offset(a);start=p;total=0
            while True:
                cmd=b[p];p+=1
                if cmd==255:break
                if cmd&0xe0==0xe0: n=((cmd&3)<<8)+b[p]+1;p+=1;cmd=(cmd<<3)&0xe0
                else:n=(cmd&31)+1;cmd&=0xe0
                p+=n if cmd==0 else 2 if cmd&0x80 or cmd==0x40 else 1;total+=n
                assert p-start<0x1000 and total<=0x800
            assert total==(0x800 if i>=105 else 0x600)
            wr.writerow([w,'sprite-pack',i,f'{a:06X}',p-start,total,h(b[start:p])])
