#!/usr/bin/env python3
"""Validate private SoundLink PCM and map measured broadcast time to sample frames."""
import argparse
import hashlib
import json
import re
import struct
import wave
from pathlib import Path
from fractions import Fraction


def integer(v, lo, hi):
    if type(v) is not int or not lo <= v <= hi:
        raise ValueError(f"expected integer in [{lo}, {hi}]")
    return v


def inspect(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b''):
            h.update(chunk)
    # MSU1: 8-byte header followed by 44.1 kHz stereo S16LE samples.
    with path.open('rb') as f:
        header = f.read(8)
        if header[:4] == b'MSU1':
            n = path.stat().st_size - 8
            if len(header) != 8 or n <= 0 or n % 4 or int.from_bytes(header[4:], 'little') >= n // 4:
                raise ValueError('invalid MSU1 PCM')
            return dict(sha256=h.hexdigest(), rate=44100, frames=n // 4, channels=2)
    with wave.open(str(path), 'rb') as w:
        rate, frames = w.getframerate(), w.getnframes()
        channels, width = w.getnchannels(), w.getsampwidth()
        if w.getcomptype() != 'NONE' or width != 2 or channels not in (1, 2):
            raise ValueError('expected mono/stereo signed 16-bit PCM WAV')
        integer(rate, 1, 192000)
        integer(frames, 1, 2**63 - 1)
        remaining = frames
        while remaining:
            n = min(remaining, 65536)
            if len(w.readframes(n)) != n * channels * width:
                raise ValueError('truncated PCM')
            remaining -= n
    return dict(sha256=h.hexdigest(), rate=rate, frames=frames, channels=channels)


def validate(m, actual):
    integer(m['version'], 1, 1)
    integer(m['episode'], 1, 4)
    if m['kind'] not in ('original-clean', 'original-mixed', 'reconstruction', 'synthetic'):
        raise ValueError('unknown source kind')
    if not isinstance(m['provenance'], str) or not m['provenance'].strip():
        raise ValueError('missing provenance')
    if not re.fullmatch('[0-9a-f]{64}', m['pcm']['sha256']) or m['pcm'] != actual:
        raise ValueError('PCM identity/format mismatch')
    prior_time = prior_sample = 0
    for s in m['segments']:
        a, b = s['anchors']
        for anchor in (a, b):
            integer(anchor['ms'], 0, 3600000)
            integer(anchor['frame'], 0, actual['frames'])
            integer(anchor['uncertainty_ms'], 0, 60000)
            if not isinstance(anchor['evidence'], str) or not anchor['evidence'].strip():
                raise ValueError('missing anchor evidence')
        if not prior_time <= a['ms'] < b['ms'] or not prior_sample <= a['frame'] < b['frame']:
            raise ValueError('segments must be ordered, positive and nonoverlapping')
        prior_time, prior_sample = b['ms'], b['frame']
    return m


def locate(m, ms):
    integer(ms, 0, 3600000)
    for s in m['segments']:
        a, b = s['anchors']
        if a['ms'] <= ms < b['ms']:
            f = a['frame'] + (ms - a['ms']) * (b['frame'] - a['frame']) // (b['ms'] - a['ms'])
            return f
    return None  # missing evidence, never extrapolate or bridge a cut


def report(m):
    rate = m['pcm']['rate']
    coverage = sum(s['anchors'][1]['ms'] - s['anchors'][0]['ms'] for s in m['segments'])
    return dict(episode=m['episode'], kind=m['kind'], covered_ms=coverage,
                uncovered_ms=3600000 - coverage, segments=[
                    dict(start_ms=a['ms'], end_ms=b['ms'],
                         rate_ratio=str(Fraction((b['frame'] - a['frame']) * 1000,
                                                 (b['ms'] - a['ms']) * rate)),
                         max_anchor_uncertainty_ms=max(a['uncertainty_ms'], b['uncertainty_ms']))
                    for a, b in (s['anchors'] for s in m['segments'])])


def pack_map(m, actual):
    """Pack already validated private alignment data; keep source hash and role."""
    validate(m, actual)
    kinds = {'original-clean': 1, 'original-mixed': 2, 'reconstruction': 3, 'synthetic': 4}
    integer(actual['rate'], 8000, 96000)
    integer(actual['frames'], 1, 0x7fffffff // (actual['channels'] * 2))
    integer(len(m['segments']), 0, 4096)
    header = struct.pack('<4s7I32s', b'ASLM', 1, m['episode'], kinds[m['kind']], actual['rate'],
                         actual['channels'], actual['frames'], len(m['segments']), bytes.fromhex(actual['sha256']))
    return header + b''.join(struct.pack('<4I', a['ms'], b['ms'], a['frame'], b['frame'])
                            for a, b in (s['anchors'] for s in m['segments']))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('wav', type=Path)
    p.add_argument('--manifest', type=Path)
    p.add_argument('--at-ms', type=int)
    p.add_argument('--export-map', type=Path, help='write private desktop alignment map; never overwrite')
    args = p.parse_args()
    try:
        info = inspect(args.wav)
        if args.manifest is None:
            if args.at_ms is not None or args.export_map is not None:
                p.error('--at-ms and --export-map require --manifest')
            result = info
        else:
            m = validate(json.loads(args.manifest.read_text(encoding='utf-8')), info)
            if args.export_map is not None:
                with args.export_map.open('xb') as out:
                    out.write(pack_map(m, info))
            result = report(m) if args.at_ms is None else dict(ms=args.at_ms, frame=locate(m, args.at_ms))
        print(json.dumps(result, indent=2))
    except (OSError, EOFError, ValueError, KeyError, TypeError, wave.Error, struct.error) as e:
        p.exit(1, f'{e}\n')


if __name__ == '__main__':
    main()
