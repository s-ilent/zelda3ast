#!/usr/bin/env python3
"""Audit special-object and door-stream shape in original ROMs (no asset export)."""
import csv, hashlib, json, sys, zipfile
from pathlib import Path
corpus,out=map(Path,sys.argv[1:3]);out.mkdir(parents=True,exist_ok=True)
hashes=json.loads((Path(__file__).parent/'input-hashes.json').read_text())
def off(a): return ((a>>16)&31)*0x8000+(a&0x7fff)
def word(b,p): return int.from_bytes(b[p:p+2],'little')
rows=[];counts=[];types=set()
with zipfile.ZipFile(corpus/'AST-PC-Corpus.zip') as z:
 for w in range(1,5):
  b=z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs')))
  digest=hashlib.sha256(b).hexdigest();assert digest==hashes[f'original_w{w}'];bank=b[off(0x9f8000):off(0x9f8000)+0x8000];count=0
  for room in range(144):
   p=word(bank,0x21+room*3)&0x7fff;start=p;p+=1;special=[];layercounts=[]
   for layer in (2,1):
    n=0
    while word(bank,p)!=0xffff:
     xy,typ=word(bank,p),word(bank,p+2);assert xy&255<64 and xy>>8<64 and typ%2==0 and typ<=48
     special.append(typ);types.add(typ);p+=4;n+=1
    p+=2;layercounts.append(n)
   assert word(bank,p)==0xfff0;p+=2
   assert p==(word(bank,0x1d1+room*3)&0x7fff)
   doorstart=p
   while word(bank,p)!=0xffff:
    p+=2;assert p+2<=len(bank)
   count+=len(special)
   rows.append([w,room,f'9f{start+0x8000:04x}',*layercounts,';'.join(str(t) for t in sorted(set(special))),f'9f{doorstart+0x8000:04x}',(p-doorstart)//2,word(b,off(0x818878)),word(b,off(0x8188a3)),digest])
  counts.append(count)
assert counts==[264,390,652,334] and len(types)==18
with (out/'original-room-object-provenance.csv').open('w',newline='') as f:
 wr=csv.writer(f);wr.writerow(['week','room','layout_address','layer2_objects','layer1_objects','special_types','door_address','door_count','block_table_bytes','torch_table_bytes','original_sha256']);wr.writerows(rows)
print('rooms',len(rows),'special records',counts,'types',sorted(types))
