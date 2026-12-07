#!/usr/bin/env python3
"""Prove the original continuation/retained restoration correspondence.
Inputs are the same pinned corpus and restored archives as run_compare.py.
Output contains addresses and digests only, not ROM payloads.
"""
import csv, hashlib, json, sys, zipfile
from pathlib import Path
root=Path(sys.argv[1]);out=Path(sys.argv[2]);hashes=json.loads((Path(__file__).parent/'input-hashes.json').read_text())
sha=lambda b:hashlib.sha256(b).hexdigest()
def off(a):return ((a>>16)&127)*32768+(a&32767)
def read(b,a,n):return b[off(a):off(a)+n]
def u16(b,i):return int.from_bytes(b[i:i+2],'little')
rows=[]
for w,start in enumerate((0x8cd020,0x8cdec4,0x8ce1da,0x8ce85b),1):
    with zipfile.ZipFile(root/'AST-PC-Corpus.zip') as z:orig=z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs')))
    with zipfile.ZipFile(root/f'ast{w}.zip') as z:
        rest=z.read(next(n for n in z.namelist() if n.endswith('.smc')));rest=rest[len(rest)%32768:]
    assert sha(orig)==hashes[f'original_w{w}'] and sha(rest)==hashes[f'restored_w{w}']
    o,r=read(orig,start,0x19b),read(rest,start,0x19b)
    # Changes confined to the replacement jump, SRAM mapping operands, and avatar read.
    changes=[i for i,(a,b) in enumerate(zip(o,r)) if a!=b]
    assert changes==[0,1,3,0xb,0xc,0xf,0x10,0x13,0x14,0x17,0x18,0x66,0x67,0x77,0x78,0x83,0x84,0x8f,0x90,0x9b,0x9c,0xee,0xef,0x123,0x124,0x185,0x186],changes
    for variant,b,t in [('original',orig,o),('restored',rest,r)]:
        marker=read(b,0x9f800c,4);assert marker==bytes([(w-1)*2,0,0,0])
        sig=0x8c0000|u16(t,0x72);masks=0x8c0000|u16(t,0x12d);avatar=0x8c0000|u16(t,0x189)
        normalize=0x8c0000|u16(t,0x190);stage=int.from_bytes(t[0x197:0x19a],'little');h=read(b,stage,0x35)
        assert read(b,sig,2)==b'\xaa\x55'
        thresholds=b''.join(read(b,0x8c0000|u16(h,i+1),4) for i in (0x17,0x1d,0x23,0x29))
        row=dict(week=w,variant=variant,entry=f'{start:06X}',rtl=f'{start+0x19a:06X}',changed_bytes=len(changes),body_sha256=sha(t),signature=f'{sig:06X}',mask_table=f'{masks:06X}',mask_sha256=sha(read(b,masks,14)),avatar_table=f'{avatar:06X}',avatar_sha256=sha(read(b,avatar,2)),inventory_helper=f'{normalize:06X}',inventory_sha256=sha(read(b,normalize,25)),checksum_helper='808996',checksum_sha256=sha(read(b,0x808996,0xbf)),stage_helper=f'{stage:06X}',threshold_sha256=sha(thresholds))
        rows.append(row)
    for k in ('mask_sha256','avatar_sha256','inventory_sha256','threshold_sha256'):assert rows[-1][k]==rows[-2][k],(w,k)
with out.open('w',newline='') as f:
    wr=csv.DictWriter(f,fieldnames=list(rows[0]));wr.writeheader();wr.writerows(rows)
print('8 ROM profiles, original/retained continuation and four data/helper correspondences verified')
