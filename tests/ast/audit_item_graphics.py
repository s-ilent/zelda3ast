#!/usr/bin/env python3
"""Fingerprint the seven packs used by the existing native item loader, no output assets."""
import csv, hashlib, sys, zipfile
from pathlib import Path
root=Path(sys.argv[1]);out=Path(sys.argv[2]);o=lambda a:((a>>16)&127)*32768+(a&32767)
sha=lambda b:hashlib.sha256(b).hexdigest()
def packs(b):
    for kind,idx in [('spr',0),('spr',95),('spr',96),('spr',84),('spr',88),('bg',15),('bg',5)]:
        a=[0x8e8231,0x8e8152,0x8e8073] if kind=='spr' else [0x8e81be,0x8e80df,0x8e8000]
        p=sum(b[o(x)+idx]<<(8*i) for i,x in enumerate(a));i=o(p);start=i;buf=bytearray()
        if kind=='spr' and idx==0:buf=b[i:i+1536];i+=1536
        else:
            while (cmd:=b[i])!=255:
                i+=1
                if cmd&224==224:n=((cmd&3)<<8)+b[i]+1;i+=1;cmd=(cmd<<3)&224
                else:n=(cmd&31)+1;cmd&=224
                if cmd==0:buf+=b[i:i+n];i+=n
                elif cmd&128:
                    z=int.from_bytes(b[i:i+2],'little');i+=2
                    for j in range(n):buf.append(buf[z+j])
                elif not cmd&64:buf+=bytes([b[i]])*n;i+=1
                elif not cmd&32:buf+=(b[i:i+2]*((n+1)//2))[:n];i+=2
                else:buf+=bytes((b[i]+j)&255 for j in range(n));i+=1
                assert len(buf)<=1536
            i+=1
        assert len(buf)==1536
        yield kind,idx,f'{p:06X}',i-start,len(buf),sha(b[start:i]),sha(buf),sum(x!=0 for x in buf)
rows=[]
with zipfile.ZipFile(root/'AST-PC-Corpus.zip') as z:
    for w in range(1,5):
        orig=z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n))
        with zipfile.ZipFile(root/f'ast{w}.zip') as r:
            b=r.read(next(n for n in r.namelist() if n.endswith('.smc')));b=b[len(b)%32768:]
        a=list(packs(orig));c=list(packs(b))
        rows.extend([f'original_w{w}',*x] for x in a);rows.extend([f'restored_w{w}',*x] for x in c)
with out.open('w',newline='') as f:
    wr=csv.writer(f);wr.writerow(['version','kind','pack','address','stored_bytes','decoded_bytes','stored_sha256','decoded_sha256','nonzero_bytes']);wr.writerows(rows)
print(len(rows),'asset records, provenance recorded')
