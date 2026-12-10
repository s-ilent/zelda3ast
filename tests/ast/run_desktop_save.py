#!/usr/bin/env python3
"""Exercise the real SDL host's explicit original-cartridge SRAM output.

Linux SDL runtime observer; supply an already built desktop and observer.
No ROMs, assets, snapshots, or saves are written to the checkout.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import itertools
import json
import os
from pathlib import Path
import subprocess
import tempfile
import zipfile
import struct
import wave
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/ast"))
import soundlink_align as align
from pack_broadcast_replay import pack as pack_replay


def main():
    if not __debug__:
        raise SystemExit('Assertions must be enabled')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('desktop', type=Path)
    parser.add_argument('observer', type=Path)
    parser.add_argument('corpus', type=Path)
    parser.add_argument('assets', type=Path, help='authenticated ALTTP asset pack, or - for no pack')
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--routes', action='store_true', help='drive normal room exit, outdoor movement and re-entry before clean exit')
    parser.add_argument('--audio-samples', type=int, choices=(512, 2048), help='paced startup audio and reload subset')
    parser.add_argument('--late-audio', action='store_true', help='delay first real callback to exercise startup queue drain')
    parser.add_argument('--programme-kind', choices=('japanese-recording', 'english-recreation'),
                        help='mix synthetic WAV or MSU1 through the actual SDL callback')
    parser.add_argument('--programme-map', action='store_true', help='use a measured-style map with a deliberate gap and cut')
    parser.add_argument('--pause-route', action='store_true', help='pause outside and verify paced resumption')
    parser.add_argument('--resume-stall', action='store_true', help='delay audio-device resume by 180 ms; requires --pause-route')
    parser.add_argument('--input-route', action='store_true', help='test modifier release, overlapping digital inputs, analog restoration and focus loss after natural room exit')
    parser.add_argument('--explicit-config', action='store_true', help='exercise the shared leading --config option with a conflicting default')
    parser.add_argument('--packet-replay', choices=('synthetic', 'reconstruction'), help='exercise explicit native SRAM output with a test-only clock correction')
    parser.add_argument('--completion', action='store_true', help='uninterrupted Week 1 ending and explicit terminal carry through Weeks 2–4 using synthetic late-clock corrections; accelerated muted desktop')
    args = parser.parse_args()
    if args.completion and (args.routes or args.audio_samples or args.packet_replay or args.explicit_config or args.input_route or args.pause_route or args.late_audio or args.programme_kind or args.programme_map):
        parser.error('--completion is a separate accelerated, muted route')
    if args.resume_stall and not args.pause_route:
        parser.error('--resume-stall requires --pause-route')
    if args.input_route and (not args.routes or args.pause_route):
        parser.error('--input-route requires --routes and is separate from --pause-route')
    if args.pause_route and (not args.routes or not args.audio_samples):
        parser.error('--pause-route requires --routes and --audio-samples')
    if args.programme_map and not args.programme_kind:
        parser.error('--programme-map requires --programme-kind')
    if args.programme_kind and not args.audio_samples:
        parser.error('--programme-kind requires --audio-samples')
    if args.late_audio and not args.audio_samples:
        parser.error('--late-audio requires --audio-samples')
    if args.audio_samples and not args.routes:
        parser.error('--audio-samples requires --routes')
    if args.jobs < 1:
        parser.error('--jobs must be positive')
    exe, observer = (p.resolve(strict=True) for p in (args.desktop, args.observer))
    asset_args = [] if args.assets == Path('-') else ['--assets', str(args.assets.resolve(strict=True))]
    if not asset_args:
        print('Testing without the ALTTP asset pack', flush=True)
    hashes = json.loads(Path(__file__).with_name('input-hashes.json').read_text())
    with tempfile.TemporaryDirectory(prefix='ast-desktop-save-') as directory:
        root = Path(directory)
        with zipfile.ZipFile(args.corpus / 'AST-PC-Corpus.zip') as z:
            for w in range(1, 5):
                for kind, marker, suffix in (('original', f'Dai-{w}-wa', '.bs'), ('supplement', f'(Week {w})', '.sfc')):
                    data = z.read(next(n for n in z.namelist() if marker in n and n.endswith(suffix)))
                    assert hashlib.sha256(data).hexdigest() == hashes[f'{kind}_w{w}']
                    (root / f'{kind}{w}.rom').write_bytes(data)
        if args.completion:
            # Native gameplay, actual SDL events/rendering; accelerate host
            # timing only. Week 1 runs uninterrupted. Late synthetic packets
            # in the remaining sessions exercise terminal handoff, not a
            # complete historical broadcast or dungeon victory.
            (root / 'completion.ini').write_text('[Graphics]\nOutputMethod=SDL-Software\nWindowScale=1\nNewRenderer=1\n[General]\nDisableFrameDelay=1\n[Sound]\nEnableAudio=0\n')
            def finish_episode(w, a, *, late, source=None, readonly=False):
                case = root / f'completion-{w}-{a}-{int(readonly)}'
                case.mkdir()
                snapshot, output = case / 'native.sram', case / 'terminal.sram'
                env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', LD_PRELOAD=str(observer),
                           AST_TEST_EPISODE='1', AST_TEST_SRAM=str(snapshot))
                command = [str(exe), '--config', str(root / 'completion.ini'), '--campaign', 'ast', '--opening-preview',
                           '--episode', str(w), '--rom', str(root / f'original{w}.rom'), '--supplement', str(root / f'supplement{w}.rom'),
                           *asset_args, '--identity', '1', '--avatar', str(a), '--modem', 'offline']
                command += ['--sram', str(source)] if source else ['--fresh']
                if not readonly:
                    command += ['--save-out', str(output)]
                if late:
                    packet = bytearray(18)
                    packet[5:7] = b'\x01\x01'
                    packet[11:13] = bytes((57, w))
                    packet[14:16] = b'\x55\x55'
                    packet[17] = 0x21
                    replay = case / 'late.pkt'
                    replay.write_bytes(pack_replay(dict(version=1, kind='synthetic', episode=w, channel=0x2345,
                        provenance='late clock correction regression only', arrivals=[dict(poll=2000, transmission=0x2345, status=0x80, packet=packet.hex())])))
                    command += ['--broadcast-packets', str(replay)]
                before = source.read_bytes() if source else None
                result = subprocess.run(command, cwd=case, env=env, capture_output=True, text=True, timeout=600)
                assert result.returncode == 0 and 'AST episode completed.' in result.stdout, (w, a, result.returncode, result.stdout, result.stderr)
                assert 'EPISODE_OUTSIDE' in result.stdout and 'EPISODE_TERMINAL' in result.stdout
                data = snapshot.read_bytes()
                assert len(data) == 0x4000 and sum(data[:0x3000]) % 65536 == int.from_bytes(data[4:6], 'little')
                assert int.from_bytes(data[2:4], 'little') ^ int.from_bytes(data[4:6], 'little') == 65535
                assert int.from_bytes(data[0x240e:0x2410], 'little') == 2 * (w - 1)
                assert int.from_bytes(data[0x2416:0x2418], 'little') == 1 and data[0x1c] == a
                if source:
                    assert source.read_bytes() == before
                if readonly:
                    assert not output.exists()
                else:
                    assert output.read_bytes() == data
                assert not list(case.glob('*.tmp.*'))
                print(f'completion week={w} avatar={a} late={late} carry={source is not None} readonly={readonly}: ' +
                      next(l for l in result.stdout.splitlines() if l.startswith('EPISODE_TERMINAL')), flush=True)
                return output
            prior = finish_episode(1, 0, late=False)
            for w in range(2, 5):
                prior = finish_episode(w, 0, late=True, source=prior)
            for w in range(1, 5):
                finish_episode(w, 1, late=True)
            finish_episode(1, 0, late=True, readonly=True)
            print('PASS: 9 desktop terminal routes, 3 explicit carries, 1 read-only run')
            return
        if args.packet_replay:
            # A test fixture, not recovered broadcast timing. Correct the clock
            # from minute 6 to 7 before any natural room-exit route completes.
            for week in range(1, 5):
                arrivals = []
                for poll, minute, marker in ((0, 6, 0x19), (60, 7, 0x21)):
                    packet = bytearray(18)
                    packet[5:7] = b'\x01\x01'
                    packet[11:13] = bytes((minute, week))
                    packet[14:16] = b'\x55\x55'
                    packet[17] = marker
                    arrivals.append(dict(poll=poll, transmission=0x2345, status=0x80, packet=packet.hex()))
                (root / f'replay{week}.pkt').write_bytes(pack_replay(dict(version=1,
                    kind=args.packet_replay, episode=week, channel=0x2345,
                    provenance='synthetic regression inputs, not historical timing', arrivals=arrivals)))
        if args.programme_kind:
            # Deliberately different lead-in from the time-selected programme.
            rate = 32000 if args.programme_kind == 'japanese-recording' else 44100
            duration = 100 if args.packet_replay else 35
            data = struct.pack('<hh', -1000, 1000) * (rate * 2) + struct.pack('<hh', 14000, -12000) * (rate * duration)
            media = root / 'programme.pcm'
            if args.programme_kind == 'japanese-recording':
                media = root / 'programme.wav'
                with wave.open(str(media), 'wb') as f:
                    f.setparams((2, 2, rate, 0, 'NONE', 'not compressed'))
                    f.writeframes(data)
            else:
                media.write_bytes(b'MSU1' + struct.pack('<I', 0) + data)
            if args.programme_map:
                actual = align.inspect(media)
                def anchor(ms, frame):
                    return dict(ms=ms, frame=frame, uncertainty_ms=0, evidence='synthetic test anchor')
                for week in range(1, 5):
                    m = dict(version=1, episode=week, kind='original-mixed' if args.programme_kind == 'japanese-recording' else 'reconstruction',
                             provenance='synthetic test fixture, no real programme audio', pcm=actual, segments=[
                                 dict(anchors=[anchor(360000, rate * 2), anchor(361000, rate * 3)]),
                                 dict(anchors=[anchor(362000, rate * 4), anchor(459000 if args.packet_replay else 394000, rate * (duration + 1))])])
                    (root / f'programme{week}.map').write_bytes(align.pack_map(m, actual))
        # Test-only fast, muted software renderer. Never read a user's config.
        config_name = 'session.ini' if args.explicit_config else 'zelda3.ini'
        (root / config_name).write_text('[Graphics]\nOutputMethod=SDL-Software\nWindowScale=1\nNewRenderer=1\n[General]\nDisableFrameDelay=1\n')
        if args.explicit_config:
            # The dummy driver cannot open an OpenGL window. Falling back to
            # the default instead of honoring --config must fail the test.
            (root / 'zelda3.ini').write_text('[Graphics]\nOutputMethod=OpenGL\n[Sound]\nEnableAudio=0\n')

        def run(w, i, a, case, source=None, output=None, mode='--opening-preview', expect=0, conflict=None):
            snapshot = case / 'snapshot.sram'
            snapshot.unlink(missing_ok=True)
            env = dict(os.environ, SDL_VIDEODRIVER='dummy', LD_PRELOAD=str(observer), AST_TEST_SRAM=str(snapshot))
            if args.audio_samples:
                env['AST_TEST_STARTUP_AUDIO'] = '1'
                env['SDL_AUDIODRIVER'] = 'dummy'
                if args.late_audio:
                    env['AST_TEST_LATE_AUDIO'] = '1'
            if args.routes:
                env['AST_TEST_ROUTE'] = '1'
                if args.input_route:
                    env['AST_TEST_INPUT'] = '1'
                if args.pause_route:
                    env['AST_TEST_PAUSE'] = '1'
                    if args.resume_stall:
                        env['AST_TEST_RESUME_STALL'] = '1'
                if (i + a) % 2:
                    env['CONTROLLER'] = '1'
            if conflict:
                assert output
                env['AST_TEST_' + conflict.upper() + '_OUTPUT'] = str(output)
            command = [str(exe), '--campaign', 'ast', mode, '--episode', str(w), '--rom', str(root / f'original{w}.rom'), '--supplement', str(root / f'supplement{w}.rom'), *asset_args, '--identity', str(i), '--avatar', str(a), '--modem', 'offline']
            if args.explicit_config:
                command[1:1] = ['--config', config_name]
            command += ['--sram', str(source)] if source else ['--fresh']
            if output:
                command += ['--save-out', str(output)]
            if args.packet_replay:
                command += ['--broadcast-packets', str(root / f'replay{w}.pkt')]
                env['AST_TEST_REPLAY_SAVE'] = '1'
            if args.programme_kind:
                env['AST_TEST_PROGRAMME'] = '1'
                command += ['--broadcast-audio', str(media), '--broadcast-kind', args.programme_kind,
                            *(['--broadcast-map', str(root / f'programme{w}.map')] if args.programme_map else ['--broadcast-offset-ms', '2000'])]
            result = subprocess.run(command, cwd=case if args.audio_samples else root, env=env, capture_output=True, text=True, timeout=75)
            assert result.returncode == expect, (w, i, a, mode, result.returncode, result.stdout, result.stderr)
            if (expect == 0 or conflict) and mode == '--opening-preview':
                if args.routes:
                    marker = 'INPUT_ROUTE checks=26 errors=0 detached=3' if args.input_route else 'SAVE_ROUTE '
                    assert marker in result.stdout, result.stdout
                if args.pause_route:
                    if args.resume_stall:
                        assert result.stdout.count('RESUME_STALL injected_ms=180') == 1, result.stdout
                    print(next(l for l in result.stdout.splitlines() if l.startswith('PAUSE_ROUTE ')), flush=True)
                if args.audio_samples:
                    line = next(line for line in result.stdout.splitlines() if line.startswith('STARTUP_AUDIO '))
                    values = dict(field.split('=') for field in line.split()[1:])
                    assert int(values['startup_nonzero']) > 100
                    print(f'week={w} avatar={a} reload={source is not None} {line}', flush=True)
                    if args.programme_kind:
                        mix = next(l for l in result.stdout.splitlines() if l.startswith('PROGRAMME_AUDIO '))
                        print(mix, flush=True)
                if args.packet_replay and args.routes:
                    assert 'REPLAY_SAVE minute=7 marker=33' in result.stdout, result.stdout
                data = snapshot.read_bytes()
                assert len(data) == 16384
                checksum = int.from_bytes(data[4:6], 'little')
                assert sum(data[:0x3000]) % 65536 == checksum
                assert int.from_bytes(data[2:4], 'little') == checksum ^ 65535
                assert int.from_bytes(data[0x23e3:0x23e5], 'little') == 0x55aa
                assert int.from_bytes(data[0x240e:0x2410], 'little') == 2 * (w - 1)
                assert int.from_bytes(data[0x2416:0x2418], 'little') == i and data[0x1c] == a
                if conflict:
                    assert 'output changed or disappeared' in result.stderr
                    if conflict == 'remove':
                        assert not output.exists()
                    else:
                        assert output.read_bytes() == data[:-1] + bytes([data[-1] ^ 1])
                elif output:
                    assert output.read_bytes() == data
            else:
                assert not snapshot.exists()

        def test(t):
            w, i, a = t
            case = root / f'case-{w}-{i}-{a}'
            case.mkdir()
            dest, carry = case / 'save.sram', case / 'carry.sram'
            if args.audio_samples:
                config = (root / config_name).read_text()
                rate = 32000 if args.audio_samples == 512 else 44100
                config += f'[Sound]\nEnableAudio=1\nAudioFreq={rate}\nAudioChannels=2\nAudioSamples={args.audio_samples}\n'
                (case / config_name).write_text(config)
                if args.explicit_config:
                    (case / 'zelda3.ini').write_bytes((root / 'zelda3.ini').read_bytes())
            run(w, i, a, case, output=dest)
            run(w, i, a, case, source=dest, output=dest)
            if args.audio_samples:
                return
            before = dest.read_bytes()
            run(w, i, a, case, source=dest)
            assert dest.read_bytes() == before
            run(w, i, a, case, output=dest, expect=1)
            assert dest.read_bytes() == before
            run(w, i, a, case, output=carry, mode='--boot-check', expect=2)
            assert not carry.exists()
            if w < 4:
                run(w + 1, i, a, case, source=dest, output=carry)
                assert dest.read_bytes() == before
            if i == 1 and a == 0:
                run(w, i, a, case, source=dest, output=case / 'remove.sram', expect=1, conflict='remove')
                run(w, i, a, case, source=dest, output=case / 'replace.sram', expect=1, conflict='replace')
                assert dest.read_bytes() == before
            assert not list(case.glob('*.tmp.*'))

        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            cases = itertools.product(range(1, 5), [1] if args.audio_samples else range(1, 8), range(2))
            for n, _ in enumerate(pool.map(test, cases), 1):
                if n % 14 == 0:
                    print(f'{n}/56 passed', flush=True)
    if args.audio_samples:
        print('PASS: 8 fresh and 8 reload paced startup audio routes')
        return
    print('PASS: 56 fresh, reload, read-only, existing-destination rejection and boot-check rejection cases; 42 carry cases; 8 final output removal/replacement rejections')


if __name__ == '__main__':
    main()
