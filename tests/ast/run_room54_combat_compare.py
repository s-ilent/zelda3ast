#!/usr/bin/env python3
"""Original Week 1 room $54: combat, counter-dependent drops, recoil, enemy patrol and dungeon progression."""
import csv, hashlib, json, resource, shutil, signal, subprocess, sys, tempfile, zipfile
from pathlib import Path

if not __debug__:
    raise SystemExit("Assertions are required for differential probes")

here = Path(__file__).resolve().parent
source = here.parents[1]
corpus = Path(sys.argv[1]).resolve()
out = Path(sys.argv[2]).resolve()
out.mkdir(parents=True, exist_ok=True)
hashes = json.loads((here / 'input-hashes.json').read_text())
resource.setrlimit(resource.RLIMIT_CORE, (0, 0))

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
    roms = []
    supplements = []
    with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
        for week in range(2):
            if week:
                name = next(n for n in z.namelist() if f'Dai-{week}-wa' in n and n.endswith('.bs'))
            else:
                name = next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc'))
            data = z.read(name)
            assert hashlib.sha256(data).hexdigest() == hashes[f'original_w{week}' if week else 'us']
            path = t / f'original{week}.bs' if week else src / 'zelda3.sfc'
            path.write_bytes(data)
            roms.append(path)
            if week:
                name = next(n for n in z.namelist() if f'(Week {week})' in n and n.endswith('.sfc'))
                data = z.read(name)
                assert hashlib.sha256(data).hexdigest() == hashes[f'supplement_w{week}']
                path = t / f'supplement{week}.sfc'
                path.write_bytes(data)
                supplements.append(path)
    subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, check=True, stdout=subprocess.DEVNULL)
    common = ['cc', '-O1', '-UNDEBUG', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT']
    units = [str(p.relative_to(src)) for p in sorted((src / 'src').glob('*.c')) if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
    units += [str(p.relative_to(src)) for p in sorted((src / 'snes').glob('*.c'))]
    units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
    exe = t / 'room54_combat'
    subprocess.run(common + [str(here / 'original_room54_combat_probe.c')] + units + ['-Wl,--gc-sections', '-Wl,--wrap=cart_read,--wrap=cart_write,--wrap=ppu_read', '-lm', '-o', str(exe)], cwd=src, check=True)
    rows = []
    cases = [
        ('sword', 655, '3,3,6,2,0,0'),
        ('right-only', 655, '2,2,5,2,0,0'),
        ('left-only', 655, '1,1,5,2,0,0'),
        ('no-drop', 655, '0,0,0,2,0,0'),
        ('no-source', 519, '0,0,0,0,0,0'),
        ('contact', 533, '0,0,0,0,1,1'),
        ('patrol-0', 1200, '0,0,0,8,1,1'),
        ('patrol-29', 1200, '0,0,0,8,1,1'),
        ('patrol-117', 1200, '0,0,0,10,1,1'),
        ('patrol-255', 1200, '0,0,0,8,1,1'),
        ('moving-attack', 800, '2,2,5,6,1,1'),
        ('progression', 2900, '3,3,6,25,0,0'),
        ('acquisition', 2900, '3,3,6,18,0,0'),
    ]
    for mode, count, reward in cases:
        args = [str(exe), str(roms[1]), str(src / 'zelda3_assets.dat'), '1', str(supplements[0]), mode]
        result = subprocess.run(args, capture_output=True, text=True, timeout=480)
        if result.returncode:
            print(result.stderr[-8000:], file=sys.stderr)
            result.check_returncode()
        frames = list(csv.DictReader(result.stdout.splitlines()))
        assert len(frames) == count
        assert all(all(r[k] == '0' for k in ('wram_outside_scratch', 'sram', 'vram', 'cgram', 'oam')) and r['native_x'] == r['reference_x'] and r['native_y'] == r['reference_y'] and r['ref_pc'] == '808088' for r in frames)
        summary = ('6,1,1,1,1,1,0,0,4,0' if mode == 'contact' or mode.startswith('patrol-') else
                   '6,1,1,1,1,1,3,3,4,0' if mode == 'moving-attack' else
                   '6,1,1,1,1,1,3,3,12,1' if mode == 'progression' else '6,1,1,1,1,1,3,3,0,0')
        if mode.startswith('patrol-') or mode == 'moving-attack':
            patrol = [r for r in result.stderr.splitlines() if r.startswith(f'PATROL_FINAL,{mode},')]
            assert len(patrol) == 1
            starts0, starts1, ends0, ends1, moved0, moved1, hits = map(int, patrol[0].split(',')[2:])
            assert moved0 and moved1
            if mode == 'moving-attack':
                assert starts0 == starts1 == 1 and hits == 3
            else:
                assert min(starts0, starts1, ends0, ends1) >= 2 and hits == 0
            print(patrol[0], flush=True)
        if mode == 'acquisition':
            summary = '6,1,1,1,1,1,3,3,8,1'
            assert all(r['player_oam_scratch'] == '0' for r in frames)
            assert 'ACQUISITION_FINAL,2612,2667,2802,2803,2811,2844,1,093f,0985,9602424,9602974' in result.stderr.splitlines()
        assert f'ROOM54_FINAL,{mode},{count},{summary}' in result.stderr.splitlines()
        assert f'REWARD_FINAL,{mode},{reward}' in result.stderr.splitlines()
        if mode == 'progression':
            assert 'DESTINATION_FINAL,0054,0,0,0,16,16,095d,0ac0' in result.stderr.splitlines()
            assert 'PROGRESSION_FINAL,802,877,973,2091,2362,2378,60,60,2,1,12,0044,0054,0,25' in result.stderr.splitlines()
            assert 'RETURN_FINAL,2486,2673,2751,8000,800f,0003,01' in result.stderr.splitlines()
        if mode in ('no-source', 'contact'):
            rejected = subprocess.run(args + ['boundary'], capture_output=True, text=True, timeout=480)
            assert rejected.returncode == -signal.SIGABRT and rejected.stdout == result.stdout
            assert f'EXPECTED_GUARD,{mode},{count+1}' in rejected.stderr.splitlines()
        rows.extend(dict(mode=mode, **r) for r in frames)
        print(f'{mode}: {count} logical frames' + ('; next frame rejected' if mode in ('no-source', 'contact') else ''), flush=True)
    with (out / 'room54-combat-frames.csv').open('w', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    print(f'PASS: {len(rows)} logical frames; 2 guard rejections', flush=True)
