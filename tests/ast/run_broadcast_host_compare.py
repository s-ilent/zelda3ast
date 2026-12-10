#!/usr/bin/env python3
"""Exercise the actual native host's opt-in replay input; headless, not SDL timing."""
import argparse
import hashlib
import os
import importlib.util
import json
import shutil
import subprocess
import sys
import tempfile
import zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

here = Path(__file__).resolve().parent
root = here.parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("corpus", type=Path)
mode = parser.add_mutually_exclusive_group()
mode.add_argument("--progression", choices=("idle", "eastern", "dungeon", "sword", "carry"), help="native boot-to-terminal, natural first-dungeon entry or four-week SRAM carry; not dungeon-clear or differential acceptance")
mode.add_argument("--companion-bee", action="store_true", help="independent original companion-bee spawn, active and bottle receipt comparisons")
mode.add_argument("--outdoor-sprite-palette", action="store_true", help="independent original outdoor sprite palette routine without an ALTTP pack")
parser.add_argument("--without-base-assets", action="store_true", help="run original native host/progression without installing or extracting the ALTTP pack")
args = parser.parse_args()
if args.without_base_assets and args.companion_bee:
    parser.error("direct companion-bee probe requires its existing fixture assets")
corpus = args.corpus.resolve()
hashes = json.loads((here / 'input-hashes.json').read_text())
if not __debug__:
    raise RuntimeError('verification requires assertions')
spec = importlib.util.spec_from_file_location('pack_replay', root/'tools/ast/pack_broadcast_replay.py')
packer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(packer)


def packet(week, marker, minute=6):
    p = bytearray(18)
    p[5] = p[6] = 1
    p[11] = minute
    p[12] = week
    p[14] = p[15] = 0x55
    p[17] = marker
    return p.hex()


with tempfile.TemporaryDirectory() as tmp, zipfile.ZipFile(corpus/'AST-PC-Corpus.zip') as z:
    t = Path(tmp)
    src = t/'zelda3'
    src.mkdir()
    for directory in ('src', 'snes', 'third_party', 'assets', 'other'):
        shutil.copytree(root/directory, src/directory)
    if not args.without_base_assets and not args.outdoor_sprite_palette:
        us = z.read(next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc')))
        assert hashlib.sha256(us).hexdigest() == hashes['us']
        (src/'zelda3.sfc').write_bytes(us)
        subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, check=True, stdout=subprocess.DEVNULL)
    asset_args = [] if args.without_base_assets else ['--assets', str(src/'zelda3_assets.dat')]
    if args.without_base_assets or args.outdoor_sprite_palette:
        assert not (src/'zelda3_assets.dat').exists()
    inc = t/'include'
    inc.mkdir()
    (inc/'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
    flags = ['cc', '-O1', '-UNDEBUG', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I'+str(inc), '-DAST57_SCRATCH_AUDIT']
    units = [str(p.relative_to(src)) for p in sorted((src/'src').glob('*.c')) if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
    units += [str(p.relative_to(src)) for p in sorted((src/'snes').glob('*.c'))]
    units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
    def compile_unit(pair):
        i, unit = pair
        obj = t/f'unit{i}.o'
        subprocess.run(flags+['-c', unit, '-o', str(obj)], cwd=src, check=True)
        return str(obj)
    with ThreadPoolExecutor(max_workers=4) as pool:
        objects = list(pool.map(compile_unit, enumerate(units)))
    if args.outdoor_sprite_palette:
        exe = t/'outdoor_sprite_palette_probe'
        subprocess.run(flags+[str(here/'original_outdoor_sprite_palette_probe.c'), *objects, '-Wl,--gc-sections', '-lm', '-o', str(exe)], cwd=src, check=True)
        for week in range(1, 5):
            original = z.read(next(n for n in z.namelist() if f'Dai-{week}-wa' in n and n.endswith('.bs')))
            supplement = z.read(next(n for n in z.namelist() if f'(Week {week})' in n and n.endswith('.sfc')))
            assert hashlib.sha256(original).hexdigest() == hashes[f'original_w{week}']
            assert hashlib.sha256(supplement).hexdigest() == hashes[f'supplement_w{week}']
            orig, supp = t/'original.bs', t/'supplement.sfc'
            orig.write_bytes(original); supp.write_bytes(supplement)
            result = subprocess.run([str(exe), str(orig), str(supp), str(week)], check=True, capture_output=True, text=True, timeout=120)
            assert result.stdout.strip() == f'week={week} cases=512 steps=80640'
            print(result.stdout, end='', flush=True)
        sys.exit(0)
    if args.companion_bee:
        exe = t/'bee_probe'
        subprocess.run(flags+[str(here/'original_companion_bee_probe.c'), *objects, '-Wl,--gc-sections,--wrap=ppu_read', '-lm', '-o', str(exe)], cwd=src, check=True)
        for week in range(1, 5):
            original = z.read(next(n for n in z.namelist() if f'Dai-{week}-wa' in n and n.endswith('.bs')))
            assert hashlib.sha256(original).hexdigest() == hashes[f'original_w{week}']
            orig = t/'original.bs'; orig.write_bytes(original)
            result = subprocess.run([str(exe), str(orig), str(src/'zelda3_assets.dat'), str(week)], check=True, capture_output=True, text=True, timeout=120)
            print(result.stdout, end='', flush=True)
            rows = [dict(field.split('=') for field in line.split()) for line in result.stdout.splitlines()]
            assert len(rows) == 2 and int(rows[0]['week']) == int(rows[1]['week']) == week
            assert int(rows[0]['spawn']) == 1024 and int(rows[1]['active']) == 16384
            assert int(rows[1]['capture']) == 1024 and int(rows[1]['received']) == 128
        sys.exit(0)
    if args.progression:
        exe = t / 'episode_progression'
        subprocess.run(flags + [str(here/'original_episode_progression_probe.c'), *objects, '-Wl,--gc-sections', '-lm', '-o', str(exe)], cwd=src, check=True)
        weeks = range(1, 5) if args.progression == 'carry' else (1,)
        for week in weeks:
            original = z.read(next(n for n in z.namelist() if f'Dai-{week}-wa' in n and n.endswith('.bs')))
            supplement = z.read(next(n for n in z.namelist() if f'(Week {week})' in n and n.endswith('.sfc')))
            assert hashlib.sha256(original).hexdigest() == hashes[f'original_w{week}']
            assert hashlib.sha256(supplement).hexdigest() == hashes[f'supplement_w{week}']
            orig, supp = t/'original.bs', t/'supplement.sfc'
            orig.write_bytes(original); supp.write_bytes(supplement)
            profiles = [(i,a) for i in range(1,8) for a in range(2)] if args.progression == 'sword' else [(1,0)]
            for identity,avatar in profiles:
                output = t/f'week-{week}-terminal.srm' if args.progression == 'carry' else t/f'terminal-{identity}-{avatar}.srm'
                start = ['--fresh'] if week == 1 else ['--sram', str(t/f'week-{week-1}-terminal.srm')]
                route = args.progression if args.progression != 'carry' else 'eastern' if week == 1 else 'idle'
                print(f'Native progression: week {week}, route {route}', flush=True)
                subprocess.run([str(exe), '--campaign', 'ast', '--opening-preview', '--episode', str(week),
                                '--rom', str(orig), '--supplement', str(supp), *asset_args,
                                '--identity', str(identity), '--avatar', str(avatar), '--modem', 'offline', *start,
                                '--save-out', str(output)], env=dict(os.environ, AST_PROGRESSION_ROUTE=route),
                               check=True, timeout=600)
                if route not in ('dungeon', 'sword'):
                    assert output.stat().st_size == 0x4000
        sys.exit(0)
    exe = t/'host_probe'
    subprocess.run(flags+[str(here/'broadcast_host_probe.c'), *objects, '-Wl,--gc-sections', '-lm', '-o', str(exe)], cwd=src, check=True)
    for week in range(1, 5):
        original = z.read(next(n for n in z.namelist() if f'Dai-{week}-wa' in n and n.endswith('.bs')))
        supplement = z.read(next(n for n in z.namelist() if f'(Week {week})' in n and n.endswith('.sfc')))
        assert hashlib.sha256(original).hexdigest() == hashes[f'original_w{week}']
        assert hashlib.sha256(supplement).hexdigest() == hashes[f'supplement_w{week}']
        orig, supp = t/'original.bs', t/'supplement.sfc'
        orig.write_bytes(original); supp.write_bytes(supplement)
        manifest = dict(version=1, kind='synthetic', episode=week, channel=0x2345,
                        provenance='synthetic test fixture, not recovered timing', arrivals=[
            dict(poll=p, transmission=tx, status=status, packet=packet(week, marker, 7 if p == 60 else 6))
            for p,tx,status,marker in ((0,0x2345,0x80,0x19),(40,0x2345,4,0x33),
                                        (41,0x2344,0x80,0x33),(42,0x2345,0x80,0x21),
                                        (60,0x2345,0x80,0x21))])
        # Source provenance and record validation are part of the public packer.
        invalid = [dict(manifest, kind='original'), dict(manifest, provenance=' '),
                   dict(manifest, episode=0), dict(manifest, channel=65536),
                   dict(manifest, arrivals=list(reversed(manifest['arrivals']))),
                   dict(manifest, arrivals=[dict(manifest['arrivals'][0], packet='00')]),
                   dict(manifest, arrivals=[dict(manifest['arrivals'][0], packet=packet(week, 0, 60))])]
        for bad_manifest in invalid:
            try:
                packer.pack(bad_manifest)
            except ValueError:
                pass
            else:
                raise AssertionError('invalid packet manifest accepted')
        replay = t/'fixture.pkt' 
        replay.write_bytes(packer.pack(manifest))
        for avatar in range(2):
            common = [str(exe), '--campaign','ast','--opening-preview','--episode',str(week), '--rom',str(orig),
                      '--supplement',str(supp), *asset_args, '--identity','1',
                      '--avatar',str(avatar), '--modem','offline','--fresh']
            if not asset_args:
                # Omitting an asset pack is legal; explicitly supplying a bad one is not.
                bad_assets = t/'bad-assets.dat'
                bad_assets.write_bytes(b'invalid')
                for path in (t/'absent-assets.dat', bad_assets):
                    result = subprocess.run(common+['--assets', str(path)], capture_output=True, text=True, timeout=30)
                    assert result.returncode == 1 and 'base asset pack unreadable or wrong size' in result.stderr
            for extra in ([], ['--broadcast-packets',str(replay)]):
                subprocess.run(common+extra, check=True, timeout=30)
            bad = t/'bad.pkt'; bad.write_bytes(replay.read_bytes()[:-1])
            wrong = t/'wrong.pkt'; wrong.write_bytes(packer.pack(dict(manifest, episode=week%4+1)))
            for path in (bad,wrong):
                result = subprocess.run(common+['--broadcast-packets',str(path)], capture_output=True, text=True, timeout=30)
                assert result.returncode == 1 and 'invalid or wrong-episode broadcast replay' in result.stderr
            output = t/'must-not-exist.srm'
            check = common.copy(); check[check.index('--opening-preview')] = '--boot-check'
            result = subprocess.run(check+['--broadcast-packets',str(replay),'--save-out',str(output)], capture_output=True, timeout=30)
            assert result.returncode == 2 and not output.exists()
            for source_kind in ('synthetic', 'reconstruction'):
                replay.write_bytes(packer.pack(dict(manifest, kind=source_kind)))
                output = t/f'save-{week}-{avatar}-{source_kind}.srm'
                args = common+['--broadcast-packets',str(replay),'--save-out',str(output)]
                subprocess.run(args, check=True, timeout=30)
                assert output.stat().st_size == 0x4000
                before = output.read_bytes()
                reload = [arg for arg in args if arg != '--fresh']+['--sram',str(output)]
                subprocess.run(reload, check=True, timeout=30)
                result = subprocess.run(args, capture_output=True, timeout=30)
                assert result.returncode == 1
                readonly = [arg for arg in common if arg != '--fresh']+['--broadcast-packets',str(replay),'--sram',str(output)]
                after = output.read_bytes()
                subprocess.run(readonly, check=True, timeout=30)
                assert output.read_bytes() == after
                for path in (bad,wrong):
                    invalid_output = t/'must-not-exist.srm'
                    result = subprocess.run(common+['--broadcast-packets',str(path),'--save-out',str(invalid_output)], capture_output=True, timeout=30)
                    assert result.returncode == 1 and not invalid_output.exists()
            idle = common.copy(); idle[idle.index('offline')] = 'idle'
            result = subprocess.run(idle+['--broadcast-packets',str(replay)], capture_output=True, timeout=30)
            assert result.returncode == 2
    print('host: 16 baseline boots, 48 replay save/reload/read-only boots, 4096 native main/NMI calls, 80 invalid input rejections')
