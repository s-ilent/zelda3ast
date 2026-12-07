#!/usr/bin/env python3
"""Verify the intro-02 prefix and relocated colour setup across eight inputs."""
import csv, hashlib, json, sys, zipfile
from pathlib import Path
root=Path(sys.argv[1]); hashes=json.loads((Path(__file__).parent/'input-hashes.json').read_text())
sha=lambda b:hashlib.sha256(b).hexdigest()
addresses=[0x8ccee6,0x8cdd8a,0x8ce0a0,0x8ce721]
colors=[0x8cd5af,0x8ce453,0x8ce769,0x8cedea]
def off(a):return ((a>>16)&127)*32768+(a&32767)
wr=csv.writer(sys.stdout,lineterminator='\n');wr.writerow(['version','intro_address','color_setup_address','save_boundary','normalized_prefix_sha256','normalized_damage_loader_sha256','damage_data_address','first_read_address'])
with zipfile.ZipFile(root/'AST-PC-Corpus.zip') as z:
    common=None
    for week,(a,c) in enumerate(zip(addresses,colors),1):
        original=z.read(next(n for n in z.namelist() if f'Dai-{week}-wa' in n))
        with zipfile.ZipFile(root/f'ast{week}.zip') as r:restored=r.read(next(n for n in r.namelist() if n.endswith('.smc')))
        for kind,raw in [('original',original),('restored',restored)]:
            b=raw[len(raw)%32768:];key=f'{kind}_w{week}';assert sha(b)==hashes[key]
            prefix=b[off(a):off(a)+59];assert len(prefix)==59
            assert prefix[13]==0x22 and int.from_bytes(prefix[14:17],'little')==c
            assert b[off(c):off(c)+13]==bytes.fromhex('a920859ca940859da980859e6b')
            assert b[off(a)+59:off(a)+65]==bytes.fromhex('c230af165412' if kind=='original' else 'c230af162470')
            assert bytes.fromhex('22c8f28264c9')==prefix[-6:]
            normalized=prefix[:14]+b'\0\0\0'+prefix[17:]
            damage=b[off(0x82f2c8):off(0x82f312)]
            ptr=damage[13] | damage[17]<<8 | damage[21]<<16
            damage=bytearray(damage);damage[13]=damage[17]=0
            if common is None:common=(normalized,damage)
            assert common==(normalized,damage)
            wr.writerow([key,f'{a:06X}',f'{c:06X}',f'{a+59:06X}',sha(normalized),sha(damage),f'{ptr:06X}', '125416' if kind=='original' else '702416'])
