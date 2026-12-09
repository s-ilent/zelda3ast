#!/usr/bin/env python3
"""Private SDL check: ROM identity and filename-independent episode launch.

Only the selected episode pair is exposed to each launch. Recognition of a
restoration is not boot support. Never write corpus contents to the checkout.
"""
import argparse
import os
import shlex
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('desktop', type=Path)
    parser.add_argument('observer', type=Path)
    parser.add_argument('corpus', type=Path)
    parser.add_argument('assets', type=Path)
    parser.add_argument('--dialogue-probe', type=Path, help='optional headless original_dialogue_stream_probe executable')
    args = parser.parse_args()
    assert __debug__
    exe, observer, corpus, assets = (p.resolve() for p in (args.desktop, args.observer, args.corpus, args.assets))
    launcher = Path(__file__).resolve().parents[2] / 'tools/ast/play.py'
    recognized = rejected = sessions = dialogue_cases = 0
    with tempfile.TemporaryDirectory(prefix='ast rom info ') as tmp, zipfile.ZipFile(corpus/'AST-PC-Corpus.zip') as z:
        root = Path(tmp)
        config = root/'session.ini'
        config.write_text('[Graphics]\nOutputMethod=SDL-Software\nWindowScale=1\nNewRenderer=1\n[General]\nDisableFrameDelay=1\n[Sound]\nEnableAudio=0\n')
        env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
        # Preload the observer only in the desktop, not the Python launcher.
        wrapper = root/'observed-desktop'
        wrapper.write_text('#!/bin/sh\nexec env LD_PRELOAD=' + shlex.quote(str(observer)) + ' ' + shlex.quote(str(exe)) + ' "$@"\n')
        wrapper.chmod(0o700)
        def run(command, expect=0, **kwargs):
            result = subprocess.run(command, cwd=root, env=kwargs.pop('env', env), capture_output=True, text=True, timeout=90, **kwargs)
            assert result.returncode == expect, (command, result.returncode, result.stdout, result.stderr)
            return result.stdout
        def info(data, kind, week, original_path):
            nonlocal recognized, rejected, dialogue_cases
            path = root/'arbitrary.bin'
            for prefix in (b'', bytes(512)):
                path.write_bytes(prefix + data)
                assert run([str(exe), '--rom-info', str(path)]) == f'{kind} {week}\n'
                recognized += 1
            altered = bytearray(data)
            altered[len(altered)//2] ^= 1
            path.write_bytes(altered)
            assert not run([str(exe), '--rom-info', str(path)], expect=1)
            rejected += 1
            if args.dialogue_probe:
                path.write_bytes(data)
                print(run([str(args.dialogue_probe.resolve()), str(path), str(assets), str(original_path)]).strip())
                dialogue_cases += 1
            path.unlink()
        for week in range(1, 5):
            original = z.read(next(n for n in z.namelist() if f'Dai-{week}-wa' in n and n.endswith('.bs')))
            supplement = z.read(next(n for n in z.namelist() if f'(Week {week})' in n and n.endswith('.sfc')))
            ref = root/'reference-original.bs'
            ref.write_bytes(original)
            info(original, 'original', week, ref)
            info(supplement, 'reconstruction', week, ref)
            restored = z.read(f'English Restored ROMs/bszelda_ast{week}.smc')
            assert len(restored) == 0x400200
            info(restored[512:], 'restoration', week, ref)
            with zipfile.ZipFile(corpus/f'ast{week}.zip') as restored_zip:
                restored = restored_zip.read(restored_zip.namelist()[0])
            assert len(restored) == 0x400200
            info(restored[512:], 'restoration', week, ref)
            # No corpus naming convention or other episode inputs in this case.
            case = root/f'case-{week}'
            case.mkdir()
            rom, supp = case/'selected.bs', case/'data.sfc'
            rom.write_bytes(original); supp.write_bytes(supplement)
            base = [sys.executable, str(launcher), '--rom', str(rom), '--supplement', str(supp), '--data', str(case), '--exe', str(wrapper), '--assets', str(assets), '--config', str(config)]
            assert not run(base+[str(week%4+1)], expect=2).strip()
            assert not (case/'saves').exists()
            for wrong in (supp,):
                args_wrong = base.copy(); args_wrong[args_wrong.index('--rom')+1] = str(wrong)
                run(args_wrong, expect=2)
                assert not (case/'saves').exists()
            for avatar in (0, 1):
                dest = case/'saves'/f'identity-1-avatar-{avatar}'/f'week-{week}.sram'
                snapshot = case/'snapshot.sram'
                route_env = dict(env, AST_TEST_SRAM=str(snapshot), AST_TEST_ROUTE='1')
                command = base+['--avatar', str(avatar)]
                for readonly in (False, False, True):
                    snapshot.unlink(missing_ok=True)
                    before = dest.read_bytes() if dest.exists() else None
                    out = run(command+(['--read-only'] if readonly else []), env=route_env)
                    assert f'AST episode {week}:' in out and 'SAVE_ROUTE ' in out
                    assert dest.is_file() and len(dest.read_bytes()) == 0x4000
                    if readonly:
                        assert dest.read_bytes() == before
                    else:
                        assert dest.read_bytes() == snapshot.read_bytes()
                    sessions += 1
        # Reject an ALTTP ROM despite valid size and a malformed tiny file.
        unknown = root/'unknown.rom'
        unknown.write_bytes(z.read(next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc'))))
        run([str(exe), '--rom-info', str(unknown)], expect=1); rejected += 1
        unknown.write_bytes(b'not a rom')
        run([str(exe), '--rom-info', str(unknown)], expect=1); rejected += 1
    print(f'ROM_INFO recognized={recognized} rejected={rejected} launcher_sessions={sessions} wrong_episode_or_source=8 dialogue_cases={dialogue_cases}')


if __name__ == '__main__':
    main()
