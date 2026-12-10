#!/usr/bin/env python3
"""Independent original SPC indexed-read and overlapping ambience regressions."""
import argparse
import hashlib
import json
import subprocess
import tempfile
import zipfile
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('corpus', type=Path)
    parser.add_argument('--stress-seed', type=int, help='diagnostic single 4096-loop sequence; may fail')
    args = parser.parse_args()
    if args.stress_seed is not None and not 1 <= args.stress_seed <= 0xffffffff:
        parser.error('stress seed must be in 1..4294967295')
    if not __debug__:
        raise RuntimeError('verification requires assertions')
    here = Path(__file__).resolve().parent
    root = here.parents[1]
    hashes = json.loads((here / 'input-hashes.json').read_text())
    with tempfile.TemporaryDirectory() as tmp, zipfile.ZipFile(args.corpus / 'AST-PC-Corpus.zip') as z:
        t = Path(tmp)
        exe = t / 'spc_fade_probe'
        sources = ['tests/ast/original_spc_fade_probe.c', 'snes/apu.c', 'snes/spc.c', 'snes/dsp.c']
        subprocess.run(['cc', '-O2', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src',
                        *sources, '-Wl,--gc-sections', '-o', str(exe)], cwd=root, check=True)
        for w in range(1, 5):
            rom = z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs')))
            assert hashlib.sha256(rom).hexdigest() == hashes[f'original_w{w}']
            p = t / 'original.bs'
            p.write_bytes(rom)
            command = [str(exe), str(p)]
            if args.stress_seed is not None:
                command.append(str(args.stress_seed))
            r = subprocess.run(command, capture_output=True, text=True, timeout=120)
            print('week', w, r.stdout, end='', flush=True)
            if r.returncode:
                raise RuntimeError(f'week {w} failed ({r.returncode}): {r.stderr}')
            if args.stress_seed is None:
                assert 'indexed reads=4800 mapped targets=3360' in r.stdout.splitlines()
                assert 'fade iterations=24576 ' in r.stdout
                reject = subprocess.run([str(exe), str(p), '--unsupported-io'],
                                        capture_output=True, text=True, timeout=120)
                assert reject.returncode != 0 and reject.stdout.strip() == 'unsupported I/O fixture armed'


if __name__ == '__main__':
    main()
