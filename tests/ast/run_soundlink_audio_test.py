#!/usr/bin/env python3
"""Generate original synthetic PCM fixtures, test the host programme mixer."""
from pathlib import Path
import struct
import subprocess
import tempfile
import wave

ROOT = Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory() as t:
    root = Path(t)
    msu, wav, ramp, bad = (root / x for x in ('programme.pcm', 'programme.wav', 'ramp.wav', 'invalid.wav'))
    msu.write_bytes(b'MSU1' + struct.pack('<I', 0) + struct.pack('<hh', 1000, -1000) * 44100 + struct.pack('<hh', 2000, -2000) * 44100)
    for path, data in ((wav, struct.pack('<h', 1000) * 32000 + struct.pack('<h', 2000) * 32000),
                       (ramp, struct.pack('<10h', *range(0, 3000, 300)))):
        with wave.open(str(path), 'wb') as f:
            f.setparams((1, 2, 32000, 0, 'NONE', 'not compressed'))
            f.writeframes(data)
    bad.write_bytes(wav.read_bytes()[:-1])
    exe = root / 'soundlink-test'
    subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-I.',
                    'src/ast_soundlink.c', 'tests/ast/ast_soundlink_test.c', '-o', str(exe)], cwd=ROOT, check=True)
    subprocess.run([str(exe), str(msu), str(wav), str(ramp), str(bad)], check=True)
