#!/usr/bin/env python3
"""Prepare private original AST desktop inputs without modifying the checkout."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = ROOT / 'tests/ast/input-hashes.json'
ASSET_SHA256 = '0fe2e4bd75d70f06fb9a74cd3a9cb336c838149b831b56e8792114a89292c793'
ASSET_SIZE = 683888
ROM_SIZE = {'us': 0x100000, 'original': 0x100000, 'supplement': 0x200000}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def verified_file(path, size, expected, role):
    with path.open('rb') as f:
        data = f.read(size + 1)
    if len(data) != size or digest(data) != expected:
        raise ValueError(f'{role}: size or SHA-256 mismatch (exact headerless revision required)')
    return data


def required_roms(episodes, hashes):
    roles = {'us': (ROM_SIZE['us'], hashes['us'])}
    for week in episodes:
        for kind in ('original', 'supplement'):
            role = f'{kind}_w{week}'
            roles[role] = (ROM_SIZE[kind], hashes[role])
    return roles


def read_corpus(path, roles):
    """Select archive members by exact size/digest, not by filename or order.

    Never extract archive paths. Ignore restored/other revision images.
    Duplicate exact matches are rejected so provenance remains unambiguous.
    """
    by_size = {}
    for role, (size, sha) in roles.items():
        by_size.setdefault(size, {})[sha] = role
    found = {}
    with zipfile.ZipFile(path) as archive:
        for member in archive.infolist():
            if member.is_dir() or member.file_size not in by_size:
                continue
            with archive.open(member) as f:
                data = f.read(member.file_size + 1)
            if len(data) != member.file_size:
                raise ValueError('corpus member size mismatch')
            role = by_size[member.file_size].get(digest(data))
            if role is not None:
                if role in found:
                    raise ValueError(f'corpus: duplicate matching {role}')
                found[role] = data
    missing = roles.keys() - found.keys()
    if missing:
        raise ValueError('corpus: missing exact revision(s): ' + ', '.join(sorted(missing)))
    return found


def extract_base_assets(rom, work):
    """Invoke the upstream extractor on a clean, temporary source subset."""
    (work / 'assets').mkdir()
    (work / 'assets/sprites').mkdir()
    (work / 'other').mkdir()
    for path in (ROOT / 'assets').glob('*.py'):
        shutil.copyfile(path, work / 'assets' / path.name)
    shutil.copyfile(ROOT / 'assets/palette_usage.bin', work / 'assets/palette_usage.bin')
    shutil.copyfile(ROOT / 'other/3x5_font.png', work / 'other/3x5_font.png')
    (work / 'zelda3.sfc').write_bytes(rom)
    subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'],
                   cwd=work, check=True, stdout=subprocess.DEVNULL)
    return verified_file(work / 'zelda3_assets.dat', ASSET_SIZE, ASSET_SHA256, 'generated base asset pack')


def prepare(output, episodes, images, asset_pack=None):
    """Publish only complete, authenticated launch inputs into a new directory."""
    if output.is_symlink():
        raise ValueError('output must not be a symlink')
    output = output.resolve()
    if output.is_relative_to(ROOT.resolve()):
        raise ValueError('output must be outside the source checkout')
    if output.exists():
        raise ValueError('output already exists; choose a new private directory')
    if not output.parent.is_dir():
        raise ValueError('output parent directory must already exist')
    with tempfile.TemporaryDirectory(prefix='.ast-prepare-', dir=output.parent) as temp:
        temp = Path(temp)
        staged = temp / 'ready'
        staged.mkdir(mode=0o700)
        if asset_pack is None:
            work = temp / 'extractor'
            work.mkdir()
            asset_pack = extract_base_assets(images['us'], work)
        (staged / 'zelda3_assets.dat').write_bytes(asset_pack)
        entries = {'base_assets': {'file': 'zelda3_assets.dat', 'sha256': digest(asset_pack),
                                   'provenance': 'unmodified US ALTTP assets'}}
        for week in episodes:
            for kind in ('original', 'supplement'):
                role = f'{kind}_w{week}'
                name = f'{kind}{week}.rom'
                data = images[role]
                (staged / name).write_bytes(data)
                entries[role] = {'file': name, 'sha256': digest(data),
                                 'provenance': ('original Japanese SoundLink executable' if kind == 'original'
                                                else 'reconstructed supplemental data only')}
        (staged / 'manifest.json').write_text(json.dumps({'format': 1, 'episodes': episodes,
                                                         'inputs': entries}, indent=2) + '\n', encoding='utf-8')
        # A same-filesystem directory rename keeps failed extraction from
        # exposing partially prepared inputs. Not a concurrent-writer API.
        if output.exists():
            raise ValueError('output appeared during preparation')
        staged.rename(output)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--output', type=Path, required=True, help='new private directory outside the checkout')
    parser.add_argument('--episode', type=int, choices=range(1, 5), action='append',
                        help='select episode(s); default all four with --corpus')
    parser.add_argument('--corpus', type=Path, help='private ZIP containing exact original/supplement/US revisions')
    parser.add_argument('--original', type=Path, help='headerless original Japanese SoundLink image')
    parser.add_argument('--supplement', type=Path, help='headerless reconstructed supplemental image')
    base = parser.add_mutually_exclusive_group()
    base.add_argument('--base-rom', type=Path, help='exact headerless US ALTTP ROM')
    base.add_argument('--asset-pack', type=Path, help='existing authenticated base zelda3_assets.dat')
    args = parser.parse_args(argv)
    episodes = sorted(set(args.episode or (range(1, 5) if args.corpus else [])))
    if args.corpus:
        if args.original or args.supplement or args.base_rom:
            parser.error('--corpus cannot be combined with loose ROM paths')
    elif len(episodes) != 1 or not args.original or not args.supplement or not (args.base_rom or args.asset_pack):
        parser.error('loose inputs require one --episode, --original, --supplement and --base-rom or --asset-pack')
    try:
        hashes = json.loads(MANIFEST.read_text(encoding='utf-8'))
        roles = required_roms(episodes, hashes)
        asset_pack = None
        if args.asset_pack:
            asset_pack = verified_file(args.asset_pack, ASSET_SIZE, ASSET_SHA256, 'base asset pack')
            del roles['us']
        if args.corpus:
            images = read_corpus(args.corpus, roles)
        else:
            week = episodes[0]
            paths = {f'original_w{week}': args.original, f'supplement_w{week}': args.supplement, 'us': args.base_rom}
            images = {role: verified_file(paths[role], *spec, role) for role, spec in roles.items()}
        prepare(args.output, episodes, images, asset_pack)
    except (OSError, ValueError, KeyError, RuntimeError, zipfile.BadZipFile, subprocess.CalledProcessError) as error:
        print(f'AST preparation failed: {error}', file=sys.stderr)
        return 1
    print('Prepared authenticated AST desktop inputs for episode(s): ' + ', '.join(map(str, episodes)))
    print('Keep the entire output directory private. See docs/ast/PREPARE-DESKTOP.md for launch arguments.')
    return 0


if __name__ == '__main__':
    sys.exit(main())
