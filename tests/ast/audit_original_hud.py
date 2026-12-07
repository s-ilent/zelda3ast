#!/usr/bin/env python3
"""Record original HUD table locations, sizes and hashes; do not redistribute ROM bytes."""
import csv,hashlib,sys,zipfile
from pathlib import Path
corpus,out=map(Path,sys.argv[1:3]);out.mkdir(parents=True,exist_ok=True)
def off(a):return ((a>>16)&127)*32768+(a&32767)
with zipfile.ZipFile(corpus/'AST-PC-Corpus.zip') as z:
 roms=[z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs'))) for w in range(1,5)]
with (out/'original-hud-provenance.csv').open('w',newline='') as f:
 wr=csv.writer(f);wr.writerow(['week','kind','address','size','sha256'])
 for w,b in enumerate(roms,1):
  d=2 if w>=3 else 0
  def read(a,n):return b[off(a):off(a)+n]
  def record(kind,a,n):wr.writerow([w,kind,f'{a:06X}',n,hashlib.sha256(read(a,n)).hexdigest()])
  for kind,a,n in [('base_tilemap',0x8aed71,398),('equip_id_map',0x8ae5d6,16),('clock_tile_pairs',0x8ae76b,40),('magic_tiles',0x8aece9,136),('icon_pointers',0x8ae64f,30),('search_entry',0x8acc78,4),('equip_entry',0x8abc18,4),('rebuild_entry',0x8ae628,36)]:record(kind,a-d,n)
  for i in range(15):
   a=int.from_bytes(read(0x8ae64f-d+i*2,2),'little');e=0xe39a-d if i==14 else int.from_bytes(read(0x8ae64f-d+(i+1)*2,2),'little');assert 0<e-a<=80 and (e-a)%8==0;record(f'icon_{i+1}',0x8a0000|a,e-a)
  record('world_overworld_tail',0x8281ec,33);record('world_dungeon_hud_prefix',0x828240,69)
