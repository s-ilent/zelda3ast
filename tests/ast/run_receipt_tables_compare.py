"""Isolated original receipt prefixes; no full-frame or merge-gate claim."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile


def main():
    root = Path(__file__).resolve().parents[2]
    corpus = Path(sys.argv[1]).resolve()
    hashes = json.loads((root / 'tests/ast/input-hashes.json').read_text())
    with tempfile.TemporaryDirectory() as tmp, zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as archive:
        tmp = Path(tmp)
        probe = tmp / 'receipt_probe'
        subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-I', str(root),
                        str(root / 'tests/ast/original_receipt_tables_probe.c'),
                        str(root / 'snes/cpu.c'), '-o', str(probe)], check=True)
        for week in range(1, 5):
            name = f'BS Zelda no Densetsu - Inishie no Sekiban - Dai-{week}-wa (Japan) (SoundLink).bs'
            data = archive.read(name)
            if hashlib.sha256(data).hexdigest() != hashes[f'original_w{week}']:
                raise ValueError(f'Original week {week} hash mismatch')
            rom = tmp / 'original.bs'
            rom.write_bytes(data)
            subprocess.run([str(probe), str(rom), str(week)], check=True)


if __name__ == '__main__':
    main()
