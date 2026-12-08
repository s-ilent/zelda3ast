#!/usr/bin/env python3
"""Compare the continuous original Week 4 opening from a warm world-load fixture."""
import csv, hashlib, json, shutil, subprocess, sys, tempfile, zipfile
from pathlib import Path

if not __debug__:
    raise SystemExit('Assertions must be enabled')
if len(sys.argv) != 3:
    raise SystemExit('usage: run_week4_opening_chain_compare.py PRIVATE_CORPUS PRIVATE_RESULTS')
here = Path(__file__).resolve().parent
source = here.parents[1]
corpus, out = (Path(p).resolve() for p in sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
hashes = json.loads((here / 'input-hashes.json').read_text())

def verified(data, key):
    assert hashlib.sha256(data).hexdigest() == hashes[key], key
    return data

with tempfile.TemporaryDirectory() as tmp:
    t = Path(tmp)
    src = t / 'zelda3'
    src.mkdir()
    tracked = subprocess.check_output(['git', 'ls-files', '-z'], cwd=source).decode().split('\0')
    for name in tracked:
        if not name.startswith(('src/', 'snes/', 'third_party/', 'assets/', 'other/')):
            continue
        p = source / name
        if p.is_file():
            target = src / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(p, target)
    inc = t / 'include'
    inc.mkdir()
    (inc / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
    with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
        (src / 'zelda3.sfc').write_bytes(verified(z.read(next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc'))), 'us'))
        for w in range(1, 5):
            (t / f'original{w}.rom').write_bytes(verified(z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs'))), f'original_w{w}'))
            (t / f'supplement{w}.rom').write_bytes(verified(z.read(next(n for n in z.namelist() if f'(Week {w})' in n and n.endswith('.sfc'))), f'supplement_w{w}'))
    subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, check=True, stdout=subprocess.DEVNULL)
    units = [str(p.relative_to(src)) for p in sorted((src / 'src').glob('*.c')) if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
    units += [str(p.relative_to(src)) for p in sorted((src / 'snes').glob('*.c'))]
    units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
    exe = t / 'week4_opening_chain_probe'
    subprocess.run(['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT', str(here / 'original_week4_opening_chain_probe.c'), *units, '-Wl,--gc-sections,--wrap=cart_read,--wrap=cart_write', '-lm', '-o', str(exe)], cwd=src, check=True)
    result = subprocess.run([str(exe), str(t / 'original4.rom'), str(src / 'zelda3_assets.dat'), '4', str(t / 'supplement4.rom')], check=True, text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120)
    rows = list(csv.DictReader(result.stdout.splitlines()))
    assert len(rows) == 14 * 882
    for identity in range(1, 8):
        for avatar in range(2):
            case = [r for r in rows if r['identity'] == str(identity) and r['avatar'] == str(avatar)]
            assert [int(r['frame']) for r in case] == list(range(1, 883))
            assert all(r['week'] == '4' and r['route'] == '2' and r['ref_pc'] == '808088' and all(r[k] == '0' for k in ('wram_outside_scratch', 'sram', 'vram', 'cgram', 'oam')) for r in case)
            assert all(r['native_x'] == r['reference_x'] and r['native_y'] == r['reference_y'] for r in case)
            assert list(dict.fromkeys(int(r['message_index']) for r in case if r['module'] == '10')) == [0x127, 0x41, 0x128, 0x129, 0x12a, 0x12c]
            assert case[-1]['free_frames'] == '32' and case[-1]['player_state'] == '0'
            assert sum(int(r['free_frames']) > 0 and (r['previous_x'], r['previous_y']) != (r['native_x'], r['native_y']) for r in case) == 31
            assert f'WEEK4_OPENING_PASS {identity} {avatar} 32' in result.stderr.splitlines()
    (out / 'week4-opening-chain.csv').write_text(result.stdout)
    print(f'{len(rows)} complete warm-start logical frames; 14 identity/avatar cases; 434 movement frames passed', flush=True)
