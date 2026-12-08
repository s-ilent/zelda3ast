#!/usr/bin/env python3
"""Original AST ordinary inventory-menu differential verification.
No source ROMs or generated assets are included in this checkpoint.
"""
import hashlib, shutil, subprocess, sys, tempfile, zipfile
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
    exe=t/'inventory_menu'
    run(common+[str(here/'original_inventory_menu_probe.c')]+objs+['-Wl,--gc-sections','-lm','-o',str(exe)],cwd=src)
    rows=[]
    for w in range(1,5):
        result=run([str(exe),str(t/f'original{w}.bs'),str(assets),str(w)],stdout=subprocess.PIPE,text=True,timeout=480)
        line=result.stdout.strip()
        assert line==f'week={w} cases=23040 moved=6347 closed=1440 bottles=1103 submenus=4320 instructions=23295969',line
        rows.append(line);print(line,flush=True)
    (out/'inventory-menu-summary.txt').write_text('\n'.join(rows)+'\n')
    print('PASS: 92,160 original inventory operations',flush=True)
