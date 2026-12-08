#!/usr/bin/env python3
"""Original AST chest opening and item receipt component comparisons.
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
    probes=[('original_chest_open_probe',['-Wl,--wrap=cart_read']),
            ('original_receipt_graphics_probe',[]),
            ('original_bottle_receipt_probe',[])]
    expected=[
        ('actual week=1 placements=54 calls=108 opened=104 denied=2 missing=2 floor_locks=0','week=1 records=56 cases=896 opened=880 denied=16 big=16 instructions=484775'),
        ('actual week=2 placements=80 calls=160 opened=158 denied=2 missing=0 floor_locks=0','week=2 records=83 cases=1328 opened=1312 denied=16 big=16 instructions=900066'),
        ('actual week=3 placements=106 calls=212 opened=210 denied=2 missing=0 floor_locks=0','week=3 records=109 cases=1744 opened=1728 denied=16 big=16 instructions=1412189'),
        ('actual week=4 placements=114 calls=228 opened=226 denied=2 missing=0 floor_locks=0','week=4 records=118 cases=1888 opened=1872 denied=16 big=16 instructions=1611951'),
    ]
    rows=[]
    for name,flags in probes:
        exe=t/name
        run(common+[str(here/(name+'.c'))]+objs+['-Wl,--gc-sections','-lm']+flags+['-o',str(exe)],cwd=src)
        for w in range(1,5):
            args=[str(exe),str(t/f'original{w}.bs'),str(assets),str(w)]
            if name=='original_chest_open_probe':args.append(str(t/f'supplement{w}.sfc'))
            result=run(args,stdout=subprocess.PIPE,text=True,timeout=480)
            lines=result.stdout.strip().splitlines()
            if name=='original_chest_open_probe':
                assert tuple(lines)==expected[w-1],lines
            elif name=='original_receipt_graphics_probe':
                steps=10086244 if w==2 else 10086220
                assert lines==[f'week={w} graphics=228 instructions={steps}'],lines
            else:
                assert lines==[f'week={w} bottles=50000 changed=6197 allocated=4352 filled=1845 instructions=3943379'],lines
            rows.extend(lines);print(result.stdout,end='',flush=True)
    (out/'chest-receipt-summary.txt').write_text('\n'.join(rows)+'\n')
    print('PASS: 6,564 chest operations, 912 graphic decodes, 200,000 bottle insertion comparisons',flush=True)
