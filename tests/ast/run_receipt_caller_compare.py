#!/usr/bin/env python3
"""Private differential test of complete receive-item and chest callers.

Before Track C PR #77 integrates, --score-source accepts its exact score
source or verified excerpt from commit a92b6ffbca9e770779a9dc60d3107b92f3eab77b.
After integration the engine's actual ast_broadcast.c/h are compiled normally.
No copied score implementation or stub is checked into this branch.
"""
import argparse
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile


def main():
    root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('corpus', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--score-source', type=Path)
    args = parser.parse_args()
    corpus, out = args.corpus.resolve(), args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    manifest = json.loads((root / 'tests/ast/input-hashes.json').read_text())
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        source = work / 'zelda3'
        source.mkdir()
        files = subprocess.check_output(['git', 'ls-files', '-z'], cwd=root).decode().split('\0')
        for name in files:
            if name.startswith(('src/', 'snes/', 'assets/', 'third_party/', 'other/')) and (root / name).is_file():
                dst = source / name
                dst.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(root / name, dst)
        with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as archive:
            names = archive.namelist()
            us = archive.read(next(n for n in names if '(U)' in n and n.endswith('.smc')))
            assert hashlib.sha256(us).hexdigest() == manifest['us']
            (source / 'zelda3.sfc').write_bytes(us)
            for week in range(1, 5):
                data = archive.read(next(n for n in names if f'Dai-{week}-wa' in n and n.endswith('.bs')))
                assert hashlib.sha256(data).hexdigest() == manifest[f'original_w{week}']
                (work / f'original{week}.bs').write_bytes(data)
        subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=source,
                       stdout=subprocess.DEVNULL, check=True)
        include = work / 'include'
        include.mkdir()
        (include / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
        extra = []
        score_header = include / 'c_score_api.h'
        if (source / 'src/ast_broadcast.h').exists() and args.score_source is None:
            score_header.write_text('#include "src/ast_broadcast.h"\n')
        else:
            if not args.score_source:
                parser.error('Track C score implementation not integrated; supply --score-source from #77')
            data = args.score_source.read_text()
            begin = data.index('bool AstBroadcast_ExtractScoreTables(')
            end = data.find('\nbool ', data.index('bool AstBroadcast_AwardItemScore(') + 5)
            excerpt = data[begin:] if end < 0 else data[begin:end]
            assert hashlib.sha256(excerpt.encode()).hexdigest() == 'e4e4d67879f0690469ff5c5e6aa25dae171dd3cd18aef9f2fcfba7bf9fecabc9'
            # The exact C score excerpt references two bytewise word helpers.
            # Reproduce the definitions from the same pinned C commit; this
            # is a build adapter, not an alternative score implementation.
            score_header.write_text('#pragma once\n#include <stdint.h>\n#include <stdbool.h>\n#include <stddef.h>\ntypedef struct AstScoreTables {\n  uint16_t awards[0x51];\n  uint16_t slot[4], bank_word[4];\n} AstScoreTables;\nbool AstBroadcast_ExtractScoreTables(const uint8_t *rom, size_t size, AstScoreTables *out);\nbool AstBroadcast_AddEpisodeScore(uint8_t *ram, const AstScoreTables *tables, uint16_t award);\nbool AstBroadcast_AwardItemScore(uint8_t *ram, const AstScoreTables *tables, unsigned item);\n')
            unit = work / 'score.c'
            unit.write_text('#include "c_score_api.h"\n#include <string.h>\nstatic uint16_t ReadWord(const uint8_t *p) {\n  return p[0] | (uint16_t)p[1] << 8;\n}\nstatic void WriteWord(uint8_t *p, uint16_t v) {\n  p[0] = (uint8_t)v;\n  p[1] = (uint8_t)(v >> 8);\n}\n' + excerpt)
            extra = [str(unit)]
        flags = ['cc', '-O1', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src',
                 '-I' + str(include), '-DAST57_SCRATCH_AUDIT']
        units = [str(p.relative_to(source)) for p in sorted((source / 'src').glob('*.c'))
                 if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')]
        units += [str(p.relative_to(source)) for p in sorted((source / 'snes').glob('*.c'))]
        units += ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
        def compile_unit(entry):
            i, unit = entry
            obj = work / f'unit{i}.o'
            subprocess.run(flags + ['-c', unit, '-o', str(obj)], cwd=source, check=True)
            return str(obj)
        with concurrent.futures.ThreadPoolExecutor(max_workers=min(os.cpu_count() or 1, 4)) as pool:
            objs = list(pool.map(compile_unit, enumerate(units)))
        probe = work / 'probe'
        subprocess.run(flags + [str(root / 'tests/ast/original_receipt_caller_probe.c')] + extra + objs +
                       ['-Wl,--gc-sections', '-lm', '-o', str(probe)], cwd=source, check=True)
        for week in range(1, 5):
            result = subprocess.run([str(probe), str(work / f'original{week}.bs'),
                                     str(source / 'zelda3_assets.dat'), str(week)], capture_output=True,
                                    text=True, timeout=240)
            (out / f'week{week}.stdout').write_text(result.stdout)
            (out / f'week{week}.stderr').write_text(result.stderr)
            result.check_returncode()
            fields = dict(x.split('=') for x in result.stdout.strip().split())
            assert int(fields['week']) == week and int(fields['cases']) == 6400
            assert int(fields['chests']) == [896, 1328, 1744, 1888][week-1]
            assert int(fields['denied']) == 16 and int(fields['guards']) == 3
            print(result.stdout.strip(), flush=True)


if __name__ == '__main__':
    main()
