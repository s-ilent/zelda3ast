#!/usr/bin/env python3
"""Compare the original inter-room transition state machine and destination actor preparation/drawing."""
import csv, hashlib, json, shutil, subprocess, sys, tempfile, zipfile
from pathlib import Path

here = Path(__file__).resolve().parent
source = here.parents[1]
corpus = Path(sys.argv[1]).resolve()
out = Path(sys.argv[2]).resolve()
out.mkdir(parents=True, exist_ok=True)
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
    probes = [('original_interroom_prepare_probe', ['-Wl,--wrap=cart_read']),
              ('original_transition_actor_prep_probe', []),
              ('original_transition_actor_draw_probe', [])]
    rows, actor_rows, drawing_rows = [], [], []
    objs = []
    for i, unit in enumerate(units):
        obj = t / f'unit{i}.o'
        subprocess.run(common + ['-c', unit, '-o', str(obj)], cwd=src, check=True)
        objs.append(str(obj))
    for name, flags in probes:
        exe = t / name
        subprocess.run(common + [str(here / (name + '.c'))] + objs + ['-Wl,--gc-sections'] + flags + ['-lm', '-o', str(exe)], cwd=src, check=True)
        for week in range(1, 5):
            args = [str(exe), str(roms[week]), str(src / 'zelda3_assets.dat'), str(week)]
            if name == 'original_interroom_prepare_probe':
                args.append(str(supplements[week-1]))
            result = subprocess.run(args, capture_output=True, text=True, timeout=480)
            if result.returncode:
                print(result.stderr[-8000:], file=sys.stderr)
                result.check_returncode()
            if name == 'original_interroom_prepare_probe':
                line = result.stdout.strip()
                finish = (18844, 18060, 17168, 17460)[week-1]
                assert line == f'week={week} init=1052 prepare=1052 filter=504 upload=7364 palette=1052 scroll=1052 calls=67328 attrs=70484 arrival=1052 finish={finish}', line
                rows.append(line)
                print(line, flush=True)
            elif name == 'original_transition_actor_draw_probe':
                line = result.stdout.strip()
                assert line == f'week={week} drawing=2048', line
                drawing_rows.append(line)
                print(line, flush=True)
            else:
                cases = list(csv.DictReader(result.stdout.splitlines()))
                assert len(cases) == 1024
                assert all(c['week'] == str(week) and c['wram_non_scratch'] == '0' for c in cases)
                assert {c['type'] for c in cases} == {'A7', '1E'}
                assert all(sum(c['type'] == typ for c in cases) == 512 for typ in ('A7','1E'))
                actor_rows.extend(cases)
                print(f'week={week} actor initializers={len(cases)}', flush=True)
    (out / 'interroom-prepare-summary.txt').write_text('\n'.join(rows) + '\n')
    with (out / 'transition-actor-prep.csv').open('w', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=list(actor_rows[0]))
        writer.writeheader()
        writer.writerows(actor_rows)
    (out / 'transition-actor-draw-summary.txt').write_text('\n'.join(drawing_rows) + '\n')
    print('PASS: 4,208 staged transitions, 33,664 background DMA transfers, 269,312 scroll calls, 281,936 attribute calls, 71,532 arrival calls, 4,096 actor initializers and 8,192 actor drawing comparisons', flush=True)
