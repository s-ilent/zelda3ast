#!/usr/bin/env python3
"""Compare original offline reset through ordinary control in all four episodes."""
import hashlib, json, shutil, subprocess, sys, tempfile, zipfile
from pathlib import Path

if not __debug__:
    raise SystemExit('Assertions must be enabled')
if len(sys.argv) != 3:
    raise SystemExit('usage: run_full_offline_compare.py PRIVATE_CORPUS PRIVATE_RESULTS')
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
    for w in range(1, 5):
        with zipfile.ZipFile(corpus / f'ast{w}.zip') as z:
            b = z.read(next(n for n in z.namelist() if n.endswith('.smc')))
        (t / f'restored{w}.rom').write_bytes(verified(b[len(b) % 32768:], f'restored_w{w}'))
    subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, check=True, stdout=subprocess.DEVNULL)
    units = [str(p.relative_to(src)) for p in sorted((src / 'src').glob('*.c')) if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
    units += [str(p.relative_to(src)) for p in sorted((src / 'snes').glob('*.c'))]
    units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
    exe = t / 'offline_full_boot_probe'
    subprocess.run(['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT', str(here / 'original_offline_full_boot_probe.c'), *units, '-Wl,--gc-sections,--wrap=cart_read,--wrap=cart_write,--wrap=snes_cpuRead,--wrap=snes_cpuWrite', '-lm', '-o', str(exe)], cwd=src, check=True)
    boot_rows, opening_rows, control_rows = [], [], []
    rooms = ['0061', '004e', '0060', '000e']
    endings = ['581,22,1,03,00,00,00,00aa,025f,0d75,44', '478,22,1,03,00,00,00,0083,1d89,09a1,44', '434,22,1,03,00,00,00,00f4,0180,0d70,44', '882,32,1,03,00,00,00,012c,1cf9,0109,45']
    controls = ['22,0,0', '22,0,0', '6,0,0', '32,18,6']
    for w in range(1, 5):
        for identity in range(1, 8):
            for avatar in range(2):
                result = subprocess.run([str(exe), str(t / f'original{w}.rom'), str(t / f'supplement{w}.rom'), str(t / f'restored{w}.rom'), str(src / 'zelda3_assets.dat'), str(w), str(identity), str(avatar)], check=True, text=True, stdout=subprocess.PIPE, timeout=90)
                expected = [f'boot,{w},{identity},{avatar},16,25511,{rooms[w-1]},06', f'control,{w},{identity},{avatar},{controls[w-1]}', f'opening,{w},{identity},{avatar},{endings[w-1]}']
                assert result.stdout.splitlines() == expected, result.stdout
                boot_rows.append(expected[0].split(',', 1)[1])
                control_rows.append(expected[1].split(',', 1)[1])
                opening_rows.append(expected[2].split(',', 1)[1])
        print(f'week {w}: 14 independent offline boots passed', flush=True)
    (out / 'full-offline-world-boot.csv').write_text('week,identity,avatar,steps,apu_port_writes,room,minute\n' + '\n'.join(boot_rows) + '\n')
    (out / 'full-offline-opening.csv').write_text('week,identity,avatar,frames,free_frames,moved,module,submodule,player_state,sleep_state,message,x,y,max_vram_diffs\n' + '\n'.join(opening_rows) + '\n')
    (out / 'full-offline-control.csv').write_text('week,identity,avatar,movement_frames,follower_advances,week4_messages\n' + '\n'.join(control_rows) + '\n')
    print('56 offline reset scenarios, 33250 logical frame pairs, 1372 free-control frames passed', flush=True)
