#!/usr/bin/env python3
"""Hash original entrance tables and actual HUD DMA code without exporting game assets."""
import csv, hashlib, sys, zipfile
from pathlib import Path
corpus,out=map(Path,sys.argv[1:3]);out.mkdir(parents=True,exist_ok=True)
def off(a):return ((a>>16)&127)*32768+(a&32767)
with zipfile.ZipFile(corpus/'AST-PC-Corpus.zip') as z:
 roms=[z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs'))) for w in range(1,5)]
with (out/'original-entrance-provenance.csv').open('w',newline='') as f:
 wr=csv.writer(f);wr.writerow(['week','kind','address','size','sha256'])
 for w,b in enumerate(roms,1):
  def read(a,n):return b[off(a):off(a)+n]
  def record(kind,a,n):wr.writerow([w,kind,f'{a:06X}',n,hashlib.sha256(read(a,n)).hexdigest()])
  for name,addr,size in [('hud_dma',0x808d29,32),('entrance_prologue',0x82cf15,0xd4),('entrance_regular_records',0x82c3ce,0xb43),('episode_room_markers',0x82cf11,4),('entrance_normal_and_common',0x82cfe9,0x1f7),('episode_start_records',0x82d1e0,0x88),('episode_start_path',0x82d268,0x11b),('world_entrance_and_key_reload',0x828285,26)]:record(name,addr,size)
  for i,a in enumerate([0x82d16c,0x82d173,0x82d17a,0x82d181,0x82d188,0x82d18f,0x82d196]):
   assert read(a-1,1)==b'\xbf' and read(a+3,1)==b'\x9d'
   record(f'initial_object_table_{i}',int.from_bytes(read(a,3),'little'),128)
