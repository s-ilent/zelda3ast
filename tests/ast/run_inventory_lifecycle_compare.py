#!/usr/bin/env python3
"""Original AST inventory lifecycle and controller-driven menu/use verification.
No source ROMs or generated assets are included in this checkpoint.
"""
import csv, hashlib, shutil, subprocess, sys, tempfile, zipfile
from pathlib import Path
here=Path(__file__).resolve().parent
corpus=Path(sys.argv[1]).resolve(); out=Path(sys.argv[2]).resolve();out.mkdir(parents=True,exist_ok=True)
source=here.parents[1]
import json
hashes=json.loads((here/'input-hashes.json').read_text())
def sha(b):return hashlib.sha256(b).hexdigest()
def run(args,**kw):return subprocess.run(args,check=True,**kw)
with tempfile.TemporaryDirectory() as tmp:
    t=Path(tmp)
    # Use the live checkout (including edits to tracked files), not a historical patch stack.
    src=t/'zelda3';src.mkdir()
    tracked=subprocess.check_output(['git','ls-files','-z'],cwd=source).decode().split('\0')
    for name in tracked:
        if not name.startswith(('src/','snes/','third_party/','assets/','other/')):continue
        p=source/name
        if not p.is_file():continue
        target=src/name;target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(p,target)
    print('verification source:',subprocess.check_output(['git','rev-parse','HEAD'],cwd=source,text=True).strip(),flush=True)
    inc=t/'include';inc.mkdir();(inc/'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
    with zipfile.ZipFile(corpus/'AST-PC-Corpus.zip') as z:
        us=z.read(next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc')))
        assert sha(us)==hashes['us'];(src/'zelda3.sfc').write_bytes(us)
        for w in range(1,5):
            orig=z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs')))
            supp=z.read(next(n for n in z.namelist() if f'(Week {w})' in n and n.endswith('.sfc')))
            assert sha(orig)==hashes[f'original_w{w}'] and sha(supp)==hashes[f'supplement_w{w}']
            (t/f'original{w}.bs').write_bytes(orig);(t/f'supplement{w}.sfc').write_bytes(supp)
    run([sys.executable,'assets/restool.py','--extract-from-rom'],cwd=src,stdout=subprocess.DEVNULL)
    assets=src/'zelda3_assets.dat'
    common=['cc','-O1','-ffunction-sections','-fdata-sections','-I.','-iquote','src','-I'+str(inc),'-DAST57_SCRATCH_AUDIT']
    units=[str(p.relative_to(src)) for p in sorted((src/'src').glob('*.c')) if p.name not in ('main.c','config.c','glsl_shader.c','opengl.c')]+[str(p.relative_to(src)) for p in sorted((src/'snes').glob('*.c'))]+['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
    objs=[]
    for i,unit in enumerate(units):
        obj=t/f'unit{i}.o';run(common+['-c',unit,'-o',str(obj)],cwd=src);objs.append(str(obj))
    exe=t/'inventory_lifecycle'
    run(common+[str(here/'original_inventory_lifecycle_probe.c')]+objs+['-Wl,--gc-sections','-lm','-o',str(exe)],cwd=src)
    full=t/'inventory_full'
    run(common+[str(here/'original_overworld_properties_probe.c')]+objs+['-Wl,--gc-sections,--wrap=cart_read,--wrap=cart_write','-lm','-o',str(full)],cwd=src)
    rows=[]; frames=[]
    for w in range(1,5):
        result=run([str(exe),str(t/f'original{w}.bs'),str(assets),str(w)],stdout=subprocess.PIPE,text=True,timeout=480)
        line=result.stdout.strip()
        assert line==f'week={w} calls=126526 clear=16 slide=464 choose=1024 close=7680 bottle_draw=10944 bottle=9216 erase=87552 init=16 restore=4608 sequences=64 dispatch=5006 uploads=1198 instructions=31971593',line
        rows.append(line);print(line,flush=True)
        result=run([str(full),str(t/f'original{w}.bs'),str(assets),str(w),str(t/f'supplement{w}.sfc'),'4'],capture_output=True,text=True,timeout=480)
        rr=list(csv.DictReader(result.stdout.splitlines()))
        assert len(rr)==(5943,5180,4865,2775)[w-1]
        assert all(all(x[k]=='0' for k in ('wram_outside_scratch','sram','vram','cgram','oam')) and x['native_x']==x['reference_x'] and x['native_y']==x['reference_y'] and x['ref_pc']=='808088' for x in rr)
        assert len([x for x in result.stderr.splitlines() if x.startswith('MENU_FINAL,')])==7
        for identity in range(1,8):
            trace=[x for x in rr if int(x['identity'])==identity]
            assert trace[-1]['module']=='4' and trace[-1]['submodule']=='0'
        frames.extend(rr);print(f'week={w} menu/use logical frames={len(rr)}',flush=True)
    (out/'inventory-lifecycle-summary.txt').write_text('\n'.join(rows)+'\n')
    with (out/'inventory-gameplay.csv').open('w',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=list(frames[0]));writer.writeheader();writer.writerows(frames)
    print(f'PASS: 506,104 inventory operations, {len(frames)} logical frames',flush=True)
