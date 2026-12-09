#!/usr/bin/env python3
"""Check the existing MSVC desktop build without opening any game inputs."""
import argparse
from collections import Counter
import hashlib
from pathlib import Path
import struct
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
NS = {'m': 'http://schemas.microsoft.com/developer/msbuild/2003'}


def check_sources(root):
    expected = {p.relative_to(root).as_posix()
                for directory in ('src', 'snes') for p in (root / directory).glob('*.c')}
    project = ET.parse(root / 'zelda3.vcxproj')
    declared = Counter(node.attrib['Include'].replace('\\', '/')
                       for node in project.findall('.//m:ClCompile[@Include]', NS))
    if not expected:
        raise ValueError('No shared engine sources found')
    missing = sorted(p for p in expected if declared[p] == 0)
    duplicate = sorted(p for p in expected if declared[p] > 1)
    stale = sorted(p for p in declared if Path(p).parent.as_posix() in ('src', 'snes')
                   and p.endswith('.c') and p not in expected)
    if missing or duplicate or stale:
        raise ValueError(f'MSVC source list mismatch: missing={missing}, duplicate={duplicate}, stale={stale}')
    print(f'MSVC source list: {len(expected)} shared C files present exactly once')


def check_pe(path, dll):
    with path.open('rb') as f:
        dos = f.read(64)
        if len(dos) != 64 or dos[:2] != b'MZ':
            raise ValueError(f'{path.name}: missing DOS executable header')
        offset = struct.unpack_from('<I', dos, 60)[0]
        f.seek(offset)
        header = f.read(26)
    if len(header) != 26 or header[:4] != b'PE\0\0':
        raise ValueError(f'{path.name}: missing PE header')
    machine, optional_size, flags, magic = struct.unpack_from('<H14xHHH', header, 4)
    if machine != 0x8664 or optional_size < 2 or magic != 0x20B or bool(flags & 0x2000) != dll:
        raise ValueError(f'{path.name}: expected x64 PE32+ {"DLL" if dll else "executable"}')


def digest(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest() if hasattr(hashlib, 'file_digest') else hashlib.sha256(f.read()).hexdigest()


def check_artifacts(root, sdk):
    out = root / 'bin' / 'x64-Debug'
    exe, dll = out / 'zelda3.exe', out / 'SDL2.dll'
    check_pe(exe, False)
    check_pe(dll, True)
    dll_hash = digest(dll)
    if dll_hash != digest(sdk / 'lib' / 'x64' / 'SDL2.dll'):
        raise ValueError('Output SDL2.dll differs from the selected SDK DLL')
    print(f'zelda3.exe SHA-256: {digest(exe)}')
    print(f'SDL2.dll   SHA-256: {dll_hash}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk', type=Path, help='also check built x64 artifacts against this SDL2 SDK')
    args = parser.parse_args()
    try:
        check_sources(ROOT)
        if args.sdk:
            check_artifacts(ROOT, args.sdk)
    except (OSError, ValueError, ET.ParseError) as error:
        parser.exit(1, f'Windows build check: {error}\n')


if __name__ == '__main__':
    main()
