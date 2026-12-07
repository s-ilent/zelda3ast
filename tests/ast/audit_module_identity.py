#!/usr/bin/env python3
"""ROM table evidence and next world-load call targets; no handler equivalence inferred."""
import csv, hashlib, sys, zipfile, difflib
from pathlib import Path
corpus,out=map(Path,sys.argv[1:3]);out.mkdir(parents=True,exist_ok=True)
def off(a):return ((a>>16)&127)*32768+(a&32767)
def ptr(b,bases,i):return sum(b[off(a)+i]<<(8*j) for j,a in enumerate(bases))
def sha(b):return hashlib.sha256(b).hexdigest()
with zipfile.ZipFile(corpus/'AST-PC-Corpus.zip') as z:
    us=z.read(next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc')))
    roms=[z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs'))) for w in range(1,5)]
with (out/'module-identity-provenance.csv').open('w',newline='') as f:
    wr=csv.writer(f);wr.writerow(['week','wire_id','original_handler','canonical_id','upstream_handler','entry_prefix_similarity_48_bytes','original_prefix_sha256','status'])
    for w,b in enumerate(roms,1):
        for i in range(24):
            a=ptr(b,(0x8080ee,0x808106,0x80811e),i);p=b[off(a):off(a)+48]
            canonical=0 if i==0 else i+4 if i<=0x14 and i!=0x10 else None
            u=None if canonical is None else ptr(us,(0x808061,0x80807d,0x808099),canonical)|0x800000
            if i==0x10:assert p[0]==0x6b
            status={0:'intro integrated from fixture',1:'world prefix verified; dispatch disabled',0x10:'RTL no-op; no counterpart',0x15:'spawn-like; unmapped',0x16:'unresolved; unmapped',0x17:'unresolved; unmapped'}.get(i,'structural correspondence; handler not certified')
            similarity='' if u is None else f'{difflib.SequenceMatcher(None,p,us[off(u):off(u)+48],autojunk=False).ratio():.3f}'
            wr.writerow([w,f'{i:02X}',f'{a:06X}','' if canonical is None else f'{canonical:02X}','' if u is None else f'{u:06X}',similarity,sha(p),status])
with (out/'world-route-provenance.csv').open('w',newline='') as f:
    wr=csv.writer(f);wr.writerow(['week','routine','sha256','temporary_entrance_table_byte','hud_search_target','hud_rebuild_target','hud_item_target','message_entry','message_sha256'])
    for w,b in enumerate(roms,1):
        p=b[off(0x8281e2):off(0x828259)]; assert p[:10]==bytes.fromhex('af cc f3 7e f0 25 a5 1b d0 4a')
        def call(a):assert b[off(a)]==0x22;return f'{int.from_bytes(b[off(a)+1:off(a)+4],"little"):06X}'
        calls=[call(a) for a in (0x8281ec,0x8281f0,0x8281f4)];assert calls==[call(a) for a in (0x828240,0x828251,0x828255)]
        msg=b[off(0x9df762):off(0x9df780)];assert msg[:10]==bytes.fromhex('a5 10 c9 0c f0 17 c9 0a f0 13') and msg[-1]==0x6b
        wr.writerow([w,'8281E2',sha(p),b[off(0x828562)],*calls,'9DF762',sha(msg)])
