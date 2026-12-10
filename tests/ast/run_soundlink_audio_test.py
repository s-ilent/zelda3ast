#!/usr/bin/env python3
"""Generate original synthetic PCM fixtures, test the host programme mixer."""
from pathlib import Path
import struct
import subprocess
import tempfile
import wave
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/ast"))
import soundlink_align as align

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
    mapped = root / 'cut.wav'
    with wave.open(str(mapped), 'wb') as f:
        f.setparams((1, 2, 32000, 0, 'NONE', 'not compressed'))
        f.writeframes(struct.pack('<h', 1111) * 32000 + struct.pack('<h', 9999) * 32000 + struct.pack('<h', -2222) * 32000)
    actual = align.inspect(mapped)
    def a(ms, frame):
        return dict(ms=ms, frame=frame, uncertainty_ms=0, evidence='synthetic generated boundary')
    manifest = dict(version=1, episode=2, kind='synthetic', provenance='generated marker PCM', pcm=actual, segments=[
        dict(anchors=[a(360000, 0), a(361000, 32000)]),
        dict(anchors=[a(362000, 64000), a(364000, 96000)])])
    amap = root / 'cut.map'
    amap.write_bytes(align.pack_map(manifest, actual))
    corrupt = root / 'bad.map'
    data = bytearray(amap.read_bytes()); data[32] ^= 1; corrupt.write_bytes(data)
    malformed = root / 'overlap.map'
    data = bytearray(amap.read_bytes()); struct.pack_into('<I', data, 80, 360500); malformed.write_bytes(data)
    exe = root / 'soundlink-test' 
    subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-I.',
                    'src/ast_soundlink.c', 'src/ast_rom.c', 'tests/ast/ast_soundlink_test.c', '-o', str(exe)], cwd=ROOT, check=True)
    subprocess.run([str(exe), str(msu), str(wav), str(ramp), str(bad), str(mapped), str(amap), str(corrupt), str(malformed)], check=True)

    # Exercise the actual desktop callback, including the partial-block path.
    # Generate an include from the source instead of duplicating the mixer.
    main = (ROOT / 'src/main.c').read_text()
    start = main.index('static SDL_mutex *g_audio_mutex;')
    end = main.index('// State for sdl renderer', start)
    (root / 'desktop_audio_callback.inc').write_text(main[start:end])
    callback = root / 'desktop-programme-mute-test'
    subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-Wno-unused-parameter',
                    '-I.', '-I' + str(root), 'src/ast_soundlink.c', 'src/ast_rom.c',
                    'tests/ast/desktop_programme_mute_test.c', '-o', str(callback)], cwd=ROOT, check=True)
    subprocess.run([str(callback), str(ramp), str(mapped), str(amap)], check=True)
