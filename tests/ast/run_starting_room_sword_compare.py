#!/usr/bin/env python3
"""Original starting-room logical sword frames, then natural exit."""
import hashlib, json, shutil, subprocess, sys, tempfile, zipfile
from pathlib import Path
from full_gate_cases import execute_sword

here = Path(__file__).resolve().parent
source = here.parents[1]
corpus = Path(sys.argv[1]).resolve()
out = Path(sys.argv[2]).resolve()
if not __debug__:
    raise RuntimeError('verification requires assertions')
out.mkdir(parents=True, exist_ok=True)
if any(out.iterdir()):
    raise ValueError('Use a fresh private results directory')
hashes = json.loads((here / 'input-hashes.json').read_text())

with tempfile.TemporaryDirectory() as tmp:
    t = Path(tmp)
    src = t / 'zelda3'
    src.mkdir()
    for name in subprocess.check_output(['git', 'ls-files', '-z'], cwd=source).decode().split('\0'):
        if not name.startswith(('src/', 'snes/', 'third_party/', 'assets/', 'other/')):
            continue
        if not (source / name).is_file():
            continue
        target = src / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source / name, target)
    inc = t / 'include'
    inc.mkdir()
    (inc / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
    with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
        for week in range(5):
            if week:
                name = next(n for n in z.namelist() if f'Dai-{week}-wa' in n and n.endswith('.bs'))
            else:
                name = next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc'))
            data = z.read(name)
            assert hashlib.sha256(data).hexdigest() == hashes[f'original_w{week}' if week else 'us']
            path = t / f'original{week}.bs' if week else src / 'zelda3.sfc'
            path.write_bytes(data)
            if week:
                name = next(n for n in z.namelist() if f'(Week {week})' in n and n.endswith('.sfc'))
                data = z.read(name)
                assert hashlib.sha256(data).hexdigest() == hashes[f'supplement_w{week}']
                path = t / f'supplement{week}.sfc'
                path.write_bytes(data)
    subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, check=True, stdout=subprocess.DEVNULL)
    common = ['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT']
    units = [str(p.relative_to(src)) for p in sorted((src / 'src').glob('*.c')) if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
    units += [str(p.relative_to(src)) for p in sorted((src / 'snes').glob('*.c'))]
    units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
    exe = t / 'original_overworld_properties_probe'
    subprocess.run(common + [str(here / 'original_overworld_properties_probe.c')] + units + ['-Wl,--gc-sections', '-Wl,--wrap=cart_read,--wrap=cart_write', '-lm', '-o', str(exe)], cwd=src, check=True)
    def capture(label, cmd, **kwargs):
        result = subprocess.run(cmd, **kwargs)
        (out / (label + '.stdout')).write_text(result.stdout)
        (out / (label + '.stderr')).write_text(result.stderr)
        result.check_returncode()
        return result

    execute_sword(t, src / 'zelda3_assets.dat', out, capture)
