#!/usr/bin/env python3
"""Cold reset prefix, independently native and original, with private inputs."""
import argparse
import ctypes
import hashlib
import json
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

here = Path(__file__).resolve().parent
source = here.parents[1]


def main():
    if not __debug__:
        raise SystemExit('Assertions must be enabled for verification.')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('corpus', type=Path)
    parser.add_argument('results', type=Path)
    parser.add_argument('--desktop', action='store_true',
                        help='build the real SDL2 desktop executable and run its CLI instead of the headless host probe')
    args = parser.parse_args()
    desktop = args.desktop
    if desktop:
        missing = [tool for tool in ('make', 'sdl2-config') if shutil.which(tool) is None]
        if missing:
            raise SystemExit('Desktop verification blocked: missing ' + ', '.join(missing) +
                             '. Install SDL2 development headers/libraries and make; no headless fallback.')
        subprocess.run(['sdl2-config', '--version'], check=True)
    corpus, out = args.corpus.resolve(), args.results.resolve()
    out.mkdir(parents=True, exist_ok=True)
    hashes = json.loads((here / 'input-hashes.json').read_text())
    with tempfile.TemporaryDirectory() as tmp:
        t = Path(tmp)
        src = t / 'zelda3'
        src.mkdir()
        tracked = subprocess.check_output(['git', 'ls-files', '-z'], cwd=source).decode().split('\0')
        for name in tracked:
            if name.startswith(('src/', 'snes/', 'third_party/', 'assets/', 'other/')):
                p = source / name
                if p.is_file():
                    target = src / name
                    target.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(p, target)
        with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
            def extract(key, pattern, path):
                matches = [n for n in z.namelist() if pattern in n]
                if len(matches) != 1:
                    raise ValueError(f'{key}: expected exactly one input')
                b = z.read(matches[0])
                if hashlib.sha256(b).hexdigest() != hashes[key]:
                    raise ValueError(f'{key}: input revision mismatch')
                path.write_bytes(b)
            extract('us', '(U)', src / 'zelda3.sfc')
            for w in range(1, 5):
                extract(f'original_w{w}', f'Dai-{w}-wa', t / f'original{w}.rom')
                extract(f'supplement_w{w}', f'(Week {w})', t / f'supplement{w}.rom')
        # Independently verify portable C SHA-256 against hashlib, including
        # padding boundaries and every private ROM's manifest hash.
        lib = t / 'ast_rom_test.so'
        subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-O2',
                        '-shared', '-fPIC', 'src/ast_rom.c', '-o', str(lib)], cwd=src, check=True)
        auth = ctypes.CDLL(str(lib))
        auth.AstSha256.argtypes = [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_void_p]
        auth.AstSha256.restype = None
        auth.AstAuthenticateRoms.argtypes = [ctypes.c_char_p, ctypes.c_size_t,
                                             ctypes.c_char_p, ctypes.c_size_t, ctypes.c_uint]
        auth.AstAuthenticateRoms.restype = ctypes.c_int
        def digest(data):
            result = ctypes.create_string_buffer(32)
            auth.AstSha256(data, len(data), result)
            return result.raw.hex()
        for n in [*range(130), 255, 256, 257, 1024, 1000000]:
            data = bytes((i * 73 + 29) & 255 for i in range(n))
            assert digest(data) == hashlib.sha256(data).hexdigest()
        originals = [(t / f'original{w}.rom').read_bytes() for w in range(1, 5)]
        supplements = [(t / f'supplement{w}.rom').read_bytes() for w in range(1, 5)]
        for w in range(1, 5):
            assert digest(originals[w-1]) == hashes[f'original_w{w}']
            assert digest(supplements[w-1]) == hashes[f'supplement_w{w}']
            for i, original in enumerate(originals, 1):
                for j, supplement in enumerate(supplements, 1):
                    result = auth.AstAuthenticateRoms(original, len(original), supplement, len(supplement), w)
                    assert result == (2 if i != w else 3 if j != w else 0)
            original, supplement = originals[w-1], supplements[w-1]
            # Unsupported restored ROMs are not original or supplemental inputs.
            with zipfile.ZipFile(corpus / f'ast{w}.zip') as z:
                restored = z.read(next(n for n in z.namelist() if n.endswith('.smc')))
                restored = restored[len(restored) % 32768:]
            assert digest(restored) == hashes[f'restored_w{w}']
            assert auth.AstAuthenticateRoms(original, len(original), restored, len(restored), w) != 0
            assert auth.AstAuthenticateRoms(restored, len(restored), supplement, len(supplement), w) != 0
            assert auth.AstAuthenticateRoms(original, len(original), supplement, len(supplement), 0) == 1
            assert auth.AstAuthenticateRoms(original, len(original), supplement, len(supplement), 5) == 1
        print('135 SHA padding/length cases, 12 ROM digests, 64 revision/episode combinations and 16 invalid inputs passed', flush=True)
        subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'],
                       cwd=src, check=True, stdout=subprocess.DEVNULL)
        if desktop:
            # Build from the same private staged sources and generated assets,
            # using the normal Makefile (including main/config/SDL/renderer).
            # Never link the probe's SDL or audio lock stubs into this target.
            shutil.copyfile(source / 'Makefile', src / 'Makefile')
            subprocess.run(['make', '-j2', 'zelda3'], cwd=src, check=True)
        inc = t / 'include'
        inc.mkdir()
        (inc / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
        units = [str(p.relative_to(src)) for p in sorted((src / 'src').glob('*.c'))
                 if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
        units += [str(p.relative_to(src)) for p in sorted((src / 'snes').glob('*.c'))]
        units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
        exe = t / 'reset_probe'
        subprocess.run(['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.',
                        '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT',
                        str(here / 'original_reset_probe.c'), *units,
                        '-Wl,--gc-sections,--wrap=snes_cpuRead,--wrap=snes_cpuWrite,--wrap=cart_read,--wrap=cart_write', '-lm', '-o', str(exe)], cwd=src, check=True)
        if desktop:
            host = src / 'zelda3'
            if not host.is_file():
                raise RuntimeError('Desktop build did not produce the expected executable')
        else:
            # Same native host entry, but no actual SDL desktop build.
            host = t / 'host_probe'
            subprocess.run(['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.',
                            '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT',
                            str(here / 'ast_host_probe.c'), *units, '-Wl,--gc-sections', '-lm', '-o', str(host)], cwd=src, check=True)
        assert hashlib.sha256((src / 'zelda3_assets.dat').read_bytes()).hexdigest() == '0fe2e4bd75d70f06fb9a74cd3a9cb336c838149b831b56e8792114a89292c793'
        def host_args(w, modem, identity, avatar):
            return [str(host), '--campaign', 'ast', '--boot-check', '--episode', str(w),
                    '--rom', str(t / f'original{w}.rom'), '--supplement', str(t / f'supplement{w}.rom'),
                    '--assets', str(src / 'zelda3_assets.dat'), '--identity', str(identity),
                    '--avatar', str(avatar), '--modem', modem]
        def host_check(args, code, message):
            p = subprocess.run(args, cwd=t, capture_output=True, text=True, timeout=30)
            assert p.returncode == code and message in (p.stdout if code == 0 else p.stderr), (p.returncode, p.stdout, p.stderr)
        base = host_args(1, 'idle', 1, 0)
        host_check([str(host), '--campaign', 'ast'], 2, 'diagnostic only')
        host_check(base, 2, 'diagnostic only')
        host_check(base + ['--fresh', '--sram', 'absent'], 2, 'diagnostic only')
        host_check(base + ['--fresh', '--episode', '2'], 2, 'diagnostic only')
        host_check(base + ['--fresh', '--config', 'bad.ini'], 2, 'diagnostic only')
        host_check(base + ['--sram', 'absent'], 1, 'SRAM file missing')
        bad = t / 'bad.sram'; bad.write_bytes(bytes(8192))
        host_check(base + ['--sram', str(bad)], 1, 'invalid AST SRAM')
        def replace_arg(args, key, value):
            a = args.copy(); a[a.index(key)+1] = str(value); return a
        host_check(replace_arg(base, '--episode', 2) + ['--fresh'], 1, 'original ROM revision/episode mismatch')
        host_check(replace_arg(base, '--supplement', t / 'supplement2.rom') + ['--fresh'], 1, 'supplemental ROM revision/episode mismatch')
        host_check(replace_arg(base, '--rom', t / 'absent') + ['--fresh'], 1, 'original ROM unreadable')
        bad_assets = t / 'bad-assets.dat'; b = bytearray((src / 'zelda3_assets.dat').read_bytes()); b[-1] ^= 1; bad_assets.write_bytes(b)
        host_check(replace_arg(base, '--assets', bad_assets) + ['--fresh'], 1, 'base asset pack revision mismatch')
        bad_assets.write_bytes(b[:-1])
        host_check(replace_arg(base, '--assets', bad_assets) + ['--fresh'], 1, 'base asset pack unreadable')
        # Fresh offline service input is explicit. Exercise every episode,
        # identity and avatar through the actual host parser/indoor SPC path.
        offline_count = 0
        for w in range(1, 5):
            for identity in range(1, 8):
                for avatar in range(2):
                    args = host_args(w, "offline", identity, avatar) + ["--fresh"]
                    host_check(args, 0, f"episode {w}, room $" + ["0061", "004E", "0060", "000E"][w-1] + ", indoor SPC transferred.")
                    if not desktop:
                        preview = args.copy()
                        preview[preview.index("--boot-check")] = "--opening-preview"
                        host_check(preview, 0, f"AST opening adapter: episode {w}, {6 if w == 3 else 32 if w == 4 else 22} movement frames.")
                    offline_count += 1
        invalid_preview = base.copy()
        invalid_preview[invalid_preview.index("--boot-check")] = "--opening-preview"
        host_check(invalid_preview + ["--fresh"], 2, "diagnostic only")
        host_check(base + ["--fresh", "--opening-preview"], 2, "diagnostic only")
        assert not (t / "saves").exists()
        print(f"{offline_count} offline CLI boots; " + ("no interactive SDL preview test" if desktop else f"{offline_count} headless opening-adapter checks"), flush=True)
        host_count = 0
        # Actual original operation selection; stop before any unported bee spawn.
        bee_rows = []
        for w in range(1, 5):
            result = subprocess.check_output([str(exe), str(t / f'original{w}.rom'), str(w), 'bee-predicate'], text=True, timeout=30).strip()
            expected_bee = f'bee-predicate,{w},1280,{[128,0,16,0][w-1]}'
            assert result == expected_bee
            bee_rows.append(result.split(',', 1)[1])
        rows = []
        nmi_rows = []
        first_main_rows = []
        main_nmi_rows = []
        intro_rows = []
        graphics_rows = []
        for w in range(1, 5):
            args = [str(exe), str(t / f'original{w}.rom'),
                    str(t / f'supplement{w}.rom'), str(src / 'zelda3_assets.dat'), str(w)]
            expected = f'{w},29,808b6f,01f8,7,0,0,0,0,0,needs-bsx-detection'
            row = subprocess.check_output(args, text=True, timeout=30).strip()
            if row != expected:
                raise RuntimeError(f'week {w}: unexpected reset result: {row}')
            rows.append(row)
            for modem, steps, state in [('idle', 5744, '0,0e19,00,00'),
                                         ('unavailable', 5716, '1,ffff,12,05')]:
                actual = subprocess.check_output(args + [modem], text=True, timeout=30).splitlines()
                nmi = (f'{w},{steps},808088,01ff,2,0,0,0,0,0,{modem},{state},'
                       f'{(w - 1) * 2},needs-first-nmi')
                if actual != [expected, nmi]:
                    raise RuntimeError(f'week {w}/{modem}: unexpected startup result: {actual}')
                nmi_rows.append(nmi)
                for input_hex in ('0000', '0102'):
                    actual = subprocess.check_output(args + [modem, input_hex], text=True, timeout=30).splitlines()
                    raw, vraw = (10, 5) if w == 1 else (11, 6)
                    first_main = (f'{w},{modem},{input_hex},310,808088,01ee,{raw},0,{vraw},0,'
                                  '0,0,0,needs-first-main')
                    if actual != [expected, nmi, first_main]:
                        raise RuntimeError(f'week {w}/{modem}/{input_hex}: unexpected first NMI result: {actual}')
                    first_main_rows.append(first_main)
                    main_steps = 80709 if modem == 'idle' else 80924
                    main = f'{w},{modem},{input_hex},0,{main_steps},808088,01f4,21,37,0,{vraw},0,0,0,0'
                    second_nmi = f'{w},{modem},{input_hex},1,212,808088,01ee,14,34,0,{vraw},0,0,0,0'
                    actual = subprocess.check_output(args + [modem, input_hex, 'main'], text=True, timeout=30).splitlines()
                    step2 = 460817 if modem == 'idle' else 460824
                    step3 = 1025028 if modem == 'idle' else 1025035
                    raw3, dp3 = (19, '412c') if input_hex == '0000' else (21, '412f')
                    intro = [f'{w},{modem},{input_hex},0,{step2},808088,01f5,22,c70f,0,{vraw},0,0,0,0,0000,0000',
                             f'{w},{modem},{input_hex},1,185,808088,01ee,18,c70c,0,{vraw},0,0,0,0,0000,0000',
                             f'{w},{modem},{input_hex},2,{step3},808088,01f3,{raw3},{dp3},0,{vraw},0,0,0,0,c60f,0000']
                    extra = 7 if modem == 'unavailable' else 0
                    item_mask = '37' if w == 1 else '3f'
                    raw_item = 32 if w == 1 else 33
                    raw_tile, dp_tile = (22, '14f5') if input_hex == '0000' else (23, '14f7')
                    written0 = '000000' if input_hex == '0000' else '000003'
                    gfx = [f'{w},{modem},{input_hex},0,185,808088,01ee,16,412c,00,0,{vraw},0,0,0,0,{written0},000000',
                           f'{w},{modem},{input_hex},1,{(169469 if w == 1 else 180347) + extra},808088,01f3,{raw_item},14ff,{item_mask},0,{vraw},0,0,0,0,00412c,000000',
                           f'{w},{modem},{input_hex},2,185,808088,01ee,{raw_item-8},14fc,{item_mask},0,{vraw},0,0,0,0,000003,000000',
                           f'{w},{modem},{input_hex},3,{40038+extra},808088,01f5,28,14f7,2f,0,{vraw},0,0,0,0,{item_mask}003c,000000',
                           f'{w},{modem},{input_hex},4,185,808088,01ee,23,14f4,2f,0,{vraw},0,0,0,0,000003,000000',
                           f'{w},{modem},{input_hex},5,{931+extra},808088,01f5,{raw_tile},{dp_tile},20,0,0,0,0,0,0,0f0034,000000']
                    if actual != [expected, nmi, first_main, main, second_nmi, *intro, *gfx]:
                        raise RuntimeError(f'week {w}/{modem}/{input_hex}: unexpected main/NMI result: {actual}')
                    main_nmi_rows.extend([main, second_nmi])
                    intro_rows.extend(intro)
                    graphics_rows.extend(gfx)
        # Reopen actual 16 KiB output from an earlier independently verified
        # process. Never synthesize a later WRAM state. Each modem/identity
        # chain carries its own save through all four episodes.
        save_rows = []
        world_rows = []
        platform_rows = []
        opening_rows = []
        for modem in ('idle', 'unavailable'):
            for identity, avatar, input_hex in ((1, 0, '0000'), (7, 1, '0102')):
                prior = None
                for w in range(1, 5):
                    args = [str(exe), str(t / f'original{w}.rom'), str(t / f'supplement{w}.rom'),
                            str(src / 'zelda3_assets.dat'), str(w), modem, input_hex, 'main', str(identity), str(avatar)]
                    fresh = t / 'fresh.sram'
                    carry = t / f'carry-{w}.sram'
                    scenarios = [('fresh', 'fresh', fresh), ('reload', fresh, t / 'reload.sram')]
                    if prior is not None:
                        scenarios.append(('carry', prior, carry))
                    for mode, inp, dst in scenarios:
                        cli = host_args(w, modem, identity, avatar)
                        # Exercise relative paths from the invocation directory.
                        for key in ('--rom', '--supplement', '--assets'):
                            cli = replace_arg(cli, key, Path(cli[cli.index(key)+1]).relative_to(t))
                        if mode == 'fresh':
                            before = set(t.iterdir())
                            cli += ['--fresh']
                        else:
                            before = inp.read_bytes()
                            cli += ['--sram', str(inp.relative_to(t))]
                        host_check(cli, 0, f'episode {w}, room $'+['0061','004E','0060','000E'][w-1]+', module 03/0F/00.')
                        assert (set(t.iterdir()) if mode == 'fresh' else inp.read_bytes()) == before
                        host_count += 1
                        actual = subprocess.check_output(args + [str(inp), str(dst), 'world'], text=True, timeout=30).splitlines()
                        # Earlier checkpoints are asserted inside the same probe;
                        # the baseline suite above also fixes their exact rows.
                        steps = {
                            'fresh': ([208315,208336,208332,208332] if modem == 'idle' else [209757,209778,209774,209774]),
                            'reload': ([203942,203963,203959,203959] if modem == 'idle' else [203949,203970,203966,203966]),
                            'carry': ([0,206919,206915,206915] if modem == 'idle' else [0,208363,208357,208357]),
                        }[mode][w-1]
                        raw = 28 if w == 1 else 30 if w >= 3 and mode == 'reload' or w == 4 and mode == 'carry' else 29
                        prefix = f'{w},{modem},{input_hex},{identity},{avatar}'
                        written = '000001' if identity == 1 else '000003'
                        expected_save = [f'{prefix},0,185,808088,01ee,19,14f4,20,0,0,0,0,0,{written},000000',
                                         f'{prefix},1,{steps},808088,01f0,{raw},f5fc,{"2c" if w==1 else "2d"},0,0,0,0,0,2010f4,000000']
                        world_steps = [891431,890958,896428,899685][w-1] + (320 if modem == 'unavailable' else 0)
                        room = ['0061','004e','0060','000e'][w-1]
                        expected_world = [
                            f'{prefix},0,307,808088,01ee,{26 if w==1 else 27},f5fc,{"2c" if w==1 else "2d"},00,11,0,{29 if w==1 else 30},0,0,0,0000,000000,000000',
                            f'{prefix},1,{world_steps},828392,{"01e6" if w==1 else "01e8"},{42 if w==1 else 40},5f7f,2f,07,{21 if w==1 else 19},0,0,0,0,0,{room},{"2c" if w==1 else "2d"}f5fc,000000',
                        ]
                        if len(actual) != 18 or actual[-4:] != [*expected_save, *expected_world]:
                            raise RuntimeError(f'week {w}/{modem}/{identity}/{mode}: unexpected save/world result: {actual[-4:]}')
                        world_rows.extend(f'{mode},{row}' for row in expected_world)
                        # Additional explicitly modeled platform APU. Keep every
                        # previous comparison, accounting only for the original
                        # APU acknowledgement branch (four fewer NMI opcodes).
                        platform_dst = t / 'platform.sram'
                        platform = subprocess.check_output(args + [str(inp), str(platform_dst), 'world', 'platform-spc', 'opening'],
                                                           text=True, timeout=30).splitlines()
                        prior_rows = [row.split(',') for row in actual]
                        for row_index, step_column in [(2,3),(4,4),(6,4),(8,4),(10,4),(12,4),(14,6),(16,6)]:
                            row = prior_rows[row_index]
                            row[step_column] = str(int(row[step_column]) - 4)
                        expected_platform = [','.join(row) for row in prior_rows]
                        final = f'audio,{w},197875,01ef,{39 if w==1 else 37},5f78,2f,07,{21 if w==1 else 19},25511'
                        blocked = w == 1 and modem == 'idle'
                        if blocked:
                            opening = f'opening,{w},1,0,326,01e6,34,37,37,03,0f,00,16,0,0238,0d70,00'
                            tail = [f'bee-boundary,{w},5240,89a25c', opening]
                        else:
                            steps_open = ([0,2065111,1996244,238943] if modem == 'idle' else [2130795,2131055,2062188,241349])[w-1]
                            count = 18 if w == 4 else 500
                            pos = ['0280,0d75','1d88,0980','0178,0d70','1d08,00e8'][w-1]
                            minute = '00' if modem == 'idle' else '05'
                            opening = f'opening,{w},{count},{count},{steps_open},01d1,{67 if w==4 else 66},{45 if w==4 else 44},0,03,00,00,16,{0 if w==4 else 4},{pos},{minute}'
                            tail = [opening]
                        if platform != [*expected_platform, final, *tail]:
                            raise RuntimeError(f'week {w}/{modem}/{identity}/{mode}: unexpected platform SPC result: {platform}')
                        assert platform_dst.read_bytes() == dst.read_bytes()
                        platform_rows.append(f'{mode},{prefix},' + ','.join(final.split(',')[2:]))
                        opening_rows.append(f'{mode},{prefix},' + ','.join(opening.split(',')[2:]) + (',bee-spawn' if blocked else ',landing-complete' if w == 4 else ',wait-for-broadcast'))
                        if modem == 'idle' and identity == 1 and w == 1 and mode == 'fresh':
                            shutil.copyfile(dst, t / 'io-control.sram')
                        b = dst.read_bytes()
                        assert len(b) == 0x4000
                        mask = 4 if identity == 1 else 0x40
                        for k in range(4):
                            expected_bit = mask if k == w-1 or mode == 'carry' and modem == 'idle' and k < w-1 else 0
                            assert int.from_bytes(b[0x2e18+2*k:0x2e1a+2*k], 'little') == expected_bit
                        save_rows.extend(f'{mode},{row}' for row in expected_save)
                    if w == 1:
                        shutil.copyfile(fresh, carry)
                    prior = carry
        host_check(replace_arg(base, '--identity', 7) + ['--sram', str(t / 'io-control.sram')], 1, 'SRAM identity/avatar mismatch')
        print(f'{host_count} read-only {"real desktop executable" if desktop else "headless native host"} boot checks and 13 invalid input cases passed', flush=True)
        # Exercise real host save IO with two independent native-generated saves.
        # Fault injection wraps POSIX calls; no change to engine or reference state.
        save_test = t / 'save_io_test'
        subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-I.',
                        str(here / 'ast_save_io_test.c'), 'src/ast_save.c',
                        '-Wl,--wrap=write,--wrap=fsync,--wrap=rename', '-o', str(save_test)], cwd=src, check=True)
        fault_dir = t / 'save-io-faults'
        fault_dir.mkdir()
        subprocess.run([str(save_test), str(t / 'io-control.sram'), str(carry), str(fault_dir)], check=True)
        (out / 'original-inventory-bee-predicate.csv').write_text(
            'week,cases,spawn_required\n' + '\n'.join(bee_rows) + '\n')
        (out / 'original-opening-boot.csv').write_text(
            'scenario,week,modem,input_hex,identity,avatar,nmis,mains,steps,min_sp,max_wram_raw,max_vram_raw,last_vram_raw,'
            'module,submodule,subsubmodule,player_state,sleep_state,x_hex,y_hex,minute_hex,boundary\n'
            + '\n'.join(opening_rows) + '\n')
        print('5120 original inventory bee operation-selection comparisons; 14220 NMI and 14216 main checkpoints passed', flush=True)
        (out / 'original-world-audio-boot.csv').write_text(
            'scenario,week,modem,input_hex,identity,avatar,steps,min_sp,wram_raw,dp_diff_mask_hex,'
            'decomp_diff_mask_hex,room_scratch_mask_hex,stack_diff_bytes,apu_port_writes\n'
            + '\n'.join(platform_rows) + '\n')
        print(f'{len(platform_rows)} modeled platform-SPC world main returns passed', flush=True)
        (out / 'original-world-boot.csv').write_text(
            'scenario,week,modem,input_hex,identity,avatar,phase,steps,reference_pc,min_sp,wram_raw,dp_diff_mask_hex,'
            'decomp_diff_mask_hex,room_scratch_mask_hex,stack_diff_bytes,wram_outside_scratch_stack,vram_raw_words,'
            'sram,cgram,oam,room_hex,prior_scratch_written_hex,prior_scratch_read_early_hex\n'
            + '\n'.join(world_rows) + '\n')
        (out / 'original-save-boot.csv').write_text(
            'scenario,week,modem,input_hex,identity,avatar,phase,steps,reference_pc,min_sp,wram_raw,dp_diff_mask_hex,'
            'decomp_diff_mask_hex,wram_outside_scratch_stack,sram,vram,cgram,oam,prior_scratch_written_hex,prior_scratch_read_early_hex\n'
            + '\n'.join(save_rows) + '\n')
        (out / 'original-reset-prefix.csv').write_text(
            'week,steps,reference_pc,sp,wram_raw,wram_outside_stack,sram,vram,cgram,oam,status\n'
            + '\n'.join(rows) + '\n')
        (out / 'original-first-nmi-wait.csv').write_text(
            'week,steps,reference_pc,sp,wram_raw,wram_outside_stack,sram,vram,cgram,oam,'
            'modem,unavailable,timeout_hex,hour_hex,minute_hex,episode_index,status\n'
            + '\n'.join(nmi_rows) + '\n')
        (out / 'original-first-nmi-return.csv').write_text(
            'week,modem,input_hex,steps,reference_pc,min_sp,wram_raw,wram_outside_stack,'
            'vram_raw_words,vram_outside_stack_dma,sram,cgram,oam,status\n'
            + '\n'.join(first_main_rows) + '\n')
        (out / 'original-first-main-second-nmi.csv').write_text(
            'week,modem,first_input_hex,phase,steps,reference_pc,min_sp,wram_raw,dp_diff_mask_hex,'
            'wram_outside_dp_stack,vram_raw_words,vram_outside_prior_stack_dma,sram,cgram,oam\n'
            + '\n'.join(main_nmi_rows) + '\n')
        (out / 'original-dialogue-glyph-boot.csv').write_text(
            'week,modem,first_input_hex,stage,steps,reference_pc,min_sp,wram_raw,dp_diff_mask_hex,'
            'wram_outside_dp_stack,vram_raw_words,vram_outside_prior_stack_dma,sram,cgram,oam,'
            'second_main_dp_written_hex,second_main_dp_read_early_hex\n'
            + '\n'.join(intro_rows) + '\n')
        (out / 'original-graphics-tilemap-boot.csv').write_text(
            'week,modem,first_input_hex,stage,steps,reference_pc,min_sp,wram_raw,dp_diff_mask_hex,'
            'decomp_diff_mask_hex,wram_outside_scratch_stack,vram_raw_words,vram_outside_prior_stack_dma,'
            'sram,cgram,oam,prior_scratch_written_hex,prior_scratch_read_early_hex\n'
            + '\n'.join(graphics_rows) + '\n')
        print('204 prior cold-start checkpoints, 88 save checkpoints and 88 world-load checkpoints passed; not boot-to-gameplay')


if __name__ == '__main__':
    main()
