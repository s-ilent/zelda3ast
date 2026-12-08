#!/usr/bin/env python3
"""Original starting-room logical sword frames, then natural exit."""
import csv, hashlib, json, shutil, subprocess, sys, tempfile, zipfile
from pathlib import Path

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
    roms = []
    supplements = []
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
            roms.append(path)
            if week:
                name = next(n for n in z.namelist() if f'(Week {week})' in n and n.endswith('.sfc'))
                data = z.read(name)
                assert hashlib.sha256(data).hexdigest() == hashes[f'supplement_w{week}']
                path = t / f'supplement{week}.sfc'
                path.write_bytes(data)
                supplements.append(path)
    subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, check=True, stdout=subprocess.DEVNULL)
    common = ['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT']
    units = [str(p.relative_to(src)) for p in sorted((src / 'src').glob('*.c')) if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
    units += [str(p.relative_to(src)) for p in sorted((src / 'snes').glob('*.c'))]
    units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
    exe = t / 'starting_room_sword'
    subprocess.run(common + [str(here / 'original_overworld_properties_probe.c')] + units + ['-Wl,--gc-sections', '-Wl,--wrap=cart_read,--wrap=cart_write', '-lm', '-o', str(exe)], cwd=src, check=True)
    rows, summaries = [], []
    for week in range(1, 5):
        for sword in range(1, 4):
            result = subprocess.run([str(exe), str(roms[week]), str(src / 'zelda3_assets.dat'), str(week), str(supplements[week-1]), str(sword)], capture_output=True, text=True, timeout=480)
            if result.returncode:
                print(result.stderr[-8000:], file=sys.stderr)
                result.check_returncode()
            frames = list(csv.DictReader(result.stdout.splitlines()))
            assert len(frames) == (5019, 4256, 3941, 1851)[week-1]
            assert all(all(r[k] == '0' for k in ('wram_outside_scratch', 'player_oam_scratch', 'sram', 'vram', 'cgram', 'oam')) and r['native_x'] == r['reference_x'] and r['native_y'] == r['reference_y'] and r['ref_pc'] == '808088' for r in frames)
            keys = 'week identity sword starts ends active_frames sparkle_frames free_frames'.split()
            cases = [dict(zip(keys, line.split(',')[1:], strict=True)) for line in result.stderr.splitlines() if line.startswith('SWORD_FINAL,')]
            assert len(cases) == 7 and {int(r['identity']) for r in cases} == set(range(1, 8))
            for case in cases:
                assert case['week'] == str(week) and case['sword'] == str(sword)
                assert case['starts'] == case['ends'] == '2' and case['active_frames'] == '26'
                assert int(case['sparkle_frames']) == (0 if sword == 1 else 8)
                history = [r for r in frames if r['identity'] == case['identity']]
                assert history[-1]['module'] == '4' and history[-1]['submodule'] == '0'
                assert sum(r['module'] == '11' for r in history) == 18
            summaries.extend(cases)
            rows.extend(dict(sword=sword, **r) for r in frames)
            print(f'week={week} sword={sword} cases={len(cases)} frames={len(frames)}', flush=True)
    assert len(summaries) == 84 and len(rows) == 45201
    assert sum(int(r['steps']) for r in rows) == 364644060
    for name, records in [('starting-room-sword-frames.csv', rows), ('starting-room-sword-summary.csv', summaries)]:
        with (out / name).open('w', newline='') as f:
            writer = csv.DictWriter(f, fieldnames=list(records[0]))
            writer.writeheader()
            writer.writerows(records)
    print(f'PASS: {len(summaries)} fixtures, {len(rows)} logical frames', flush=True)
