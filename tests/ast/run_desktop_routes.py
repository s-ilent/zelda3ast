#!/usr/bin/env python3
"""Private real-SDL route checks; requires an instrumentable, authenticated build."""
import argparse
import concurrent.futures as cf
import itertools
import json
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('build', type=Path, help='directory with zelda3, orig1..4.rom, supp1..4.rom')
    p.add_argument('assets', type=Path, help='authenticated ALTTP asset pack, or - for no pack')
    p.add_argument('probe', type=Path, help='compiled desktop_route_probe.so')
    p.add_argument('results', type=Path)
    p.add_argument('--weeks', nargs='+', type=int, choices=range(1, 5), default=list(range(1, 5)))
    p.add_argument('--jobs', type=int, default=8)
    p.add_argument('--audio', action='store_true', help='paced round trips, identity 1, both avatars')
    p.add_argument('--crossing', action='store_true', help='Week 4 natural screen crossing and destination movement')
    p.add_argument('--wall-clock', action='store_true', help='use real H-counter time in crossing smoke; no image-sequence equality claim')
    args = p.parse_args()
    if args.wall_clock and not args.crossing:
        p.error('--wall-clock requires --crossing')
    if args.crossing:
        args.weeks = [4]
    build, probe, results = (x.resolve() for x in (args.build, args.probe, args.results))
    asset_args = [] if args.assets == Path('-') else ['--assets', str(args.assets.resolve(strict=True))]
    results.mkdir(parents=True, exist_ok=True)
    if not __debug__:
        raise RuntimeError('Do not disable assertions')
    routes = ['crossing'] if args.crossing else ['outdoor', 'roundtrip']
    if args.audio:
        cases = list(itertools.product(args.weeks, [1], range(2), ['crossing' if args.crossing else 'roundtrip'], ['controller']))
    else:
        cases = list(itertools.product(args.weeks, range(1, 8), range(2), routes, ['keyboard', 'controller']))
    config = '[Graphics]\nOutputMethod=SDL-Software\nWindowScale=1\nNewRenderer=1\n[General]\nDisableFrameDelay=1\n'
    config += '[Sound]\nEnableAudio=' + str(int(args.audio)) + '\nAudioFreq=32000\nAudioChannels=2\nAudioSamples=512\n'

    def run(case):
        w, identity, avatar, route, keyboard = case
        env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', LD_PRELOAD=str(probe))
        for key, val in [('CONTROLLER', keyboard == 'controller'), ('ROUNDTRIP', route == 'roundtrip'), ('ROUTE_AUDIO', args.audio), ('CROSSING', route == 'crossing'), ('REPLAY_HCOUNTER', route == 'crossing' and not args.wall_clock)]:
            if val:
                env[key] = '1'
            else:
                env.pop(key, None)
        command = [str(build/'zelda3'), '--campaign', 'ast', '--opening-preview', '--episode', str(w),
                   '--rom', str(build/f'orig{w}.rom'), '--supplement', str(build/f'supp{w}.rom'),
                   *asset_args, '--identity', str(identity), '--avatar', str(avatar), '--modem', 'offline', '--fresh']
        # Each invocation has its own config and empty working directory.
        with tempfile.TemporaryDirectory(prefix='ast-sdl-route-') as tmp:
            (Path(tmp)/'zelda3.ini').write_text(config)
            r = subprocess.run(command, cwd=tmp, env=env, capture_output=True, text=True, timeout=75)
            assert r.returncode == 0, (case, r.returncode, r.stdout, r.stderr[-4000:])
            assert sorted(x.name for x in Path(tmp).iterdir()) == ['zelda3.ini'], 'read-only preview wrote files'
        def parse(tag):
            return dict(x.split('=') for x in next(l for l in r.stdout.splitlines() if l.startswith(tag+' ')).split()[1:])
        row = parse('ROUTE_END')
        assert int(row['episode']) == w and int(row['follow']) == (w == 4)
        assert int(row['return']) == (33 if route == 'roundtrip' else 0)
        if args.crossing:
            row.update(parse('CROSSING'))
            assert row['screen'] == '0014' and int(row['destination_frames']) == 33
            assert int(row['destination_moves']) >= 20
        if args.audio:
            row.update(parse('SDL_AUDIO'))
            boundary = 'crossing_callbacks' if args.crossing else 'returned_callbacks'
            assert int(row[boundary]) > int(row['outdoor_callbacks']) > 100
            assert int(row['callbacks']) > int(row[boundary]) and int(row['nonzero']) > 1000
        else:
            assert 'SDL_AUDIO ' not in r.stdout
        return dict(identity=identity, avatar=avatar, input=keyboard, route=route, **row)

    rows = []
    with cf.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for row in pool.map(run, cases):
            rows.append(row)
            if len(rows) % 14 == 0 or args.audio:
                print(f'{len(rows)}/{len(cases)} passed', flush=True)
    if not args.audio and not args.wall_clock:
        for a, b in zip(rows[::2], rows[1::2]):
            assert {k: v for k, v in a.items() if k != 'input'} == {k: v for k, v in b.items() if k != 'input'}, (a, b)
    name = ('no-assets-' if not asset_args else '') + ('wall-' if args.wall_clock else '') + ('audio-' if args.audio else '') + ('crossing-' if args.crossing else 'routes-') + ''.join(map(str, args.weeks)) + '.json'
    (results/name).write_text(json.dumps(rows, indent=2)+'\n')
    for route in sorted(set(x['route'] for x in rows)):
        r = [x for x in rows if x['route'] == route]
        keys = ['frames', 'visible', 'events', 'outdoor_moves', 'indoor_moves']
        if args.audio:
            keys += ['callbacks', 'samples', 'nonzero']
        print(route, len(r), {k: sum(int(x[k]) for x in r) for k in keys}, flush=True)


if __name__ == '__main__':
    main()
