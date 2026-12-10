#!/usr/bin/env python3
"""Launch the shared Zelda3 desktop with private AST inputs and cartridge saves."""
import argparse
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]


def main(argv=None):
    argv = list(sys.argv[1:] if argv is None else argv)
    # Everything after -- is passed verbatim to the existing native parser.
    extra = []
    if '--' in argv:
        split = argv.index('--')
        argv, extra = argv[:split], argv[split + 1:]
    parser = argparse.ArgumentParser(description=__doc__, epilog='Pass optional native broadcast arguments after --.')
    parser.add_argument('episode', nargs='?', type=int, choices=range(1, 5), help='infer from --rom when omitted')
    parser.add_argument('--data', type=Path, default=ROOT / 'ast-corpus', help='private input/save directory; only the selected episode files are needed')
    parser.add_argument('--rom', type=Path, help='explicit original ROM path for the selected episode')
    parser.add_argument('--supplement', type=Path, help='explicit matching supplemental ROM path for the selected episode')
    parser.add_argument('--exe', type=Path, default=ROOT / ('bin/x64-Debug/zelda3.exe' if sys.platform == 'win32' else 'zelda3'))
    parser.add_argument('--assets', type=Path, help='optional authenticated ALTTP asset pack for legacy development fallback')
    parser.add_argument('--config', type=Path, default=ROOT / 'zelda3.ini')
    parser.add_argument('--identity', type=int, choices=range(1, 8), default=1)
    parser.add_argument('--avatar', type=int, choices=(0, 1), default=0)
    parser.add_argument('--carry', action='store_true', help='start the selected episode from the preceding episode save; destination must not exist')
    parser.add_argument('--read-only', action='store_true', help='do not create or update a cartridge save')
    args = parser.parse_args(argv)
    broadcast_options = {'--broadcast-audio', '--broadcast-kind', '--broadcast-offset-ms', '--broadcast-map', '--broadcast-packets'}
    # Do not let passthrough arguments override a read-only or carry session.
    # The native parser still owns all value, combination and revision checks.
    if len(extra) % 2 or any(key not in broadcast_options for key in extra[::2]):
        parser.error('Only native broadcast option/value pairs are accepted after --')
    w = args.episode
    data, exe, config = (p.resolve() for p in (args.data, args.exe, args.config))
    assets = args.assets.resolve() if args.assets else None
    if w is None and args.rom is None:
        parser.error('Choose an episode or supply --rom for automatic identification')
    original = args.rom.resolve() if args.rom else data / f'BS Zelda no Densetsu - Inishie no Sekiban - Dai-{w}-wa (Japan) (SoundLink).bs'
    if args.rom:
        for label, path in (('executable', exe), ('ROM', original)):
            if not path.is_file():
                parser.error(f'Missing {label}: {path}')
        try:
            info = subprocess.run([str(exe), '--rom-info', str(original)], stdout=subprocess.PIPE, text=True)
        except OSError as error:
            parser.error(f'Could not identify ROM: {error}')
        fields = info.stdout.split()
        if info.returncode or len(fields) != 2 or fields[1] not in ('1', '2', '3', '4'):
            parser.error('Native ROM identification failed; see diagnostic above')
        kind, detected = fields[0], int(fields[1])
        if w is not None and w != detected:
            parser.error(f'ROM belongs to episode {detected}, not episode {w}')
        if kind != 'original':
            parser.error(f'Identified {kind} episode {detected}; single-ROM restoration launch is not supported yet')
        if original.stat().st_size != 0x100000:
            parser.error('Recognized original payload, but native boot currently requires a headerless ROM')
        w = detected
    supplement = args.supplement.resolve() if args.supplement else data / f'BS Zelda - Kodai no Sekiban (Week {w}).sfc'
    for label, path in (('executable', exe), ('original SoundLink ROM', original), ('supplemental data ROM', supplement), ('configuration', config)):
        if not path.is_file():
            parser.error(f'Missing {label}: {path}')
    if assets is not None and not assets.is_file():
        parser.error(f'Missing base assets: {assets}')
    saves = data / 'saves' / f'identity-{args.identity}-avatar-{args.avatar}'
    dest = saves / f'week-{w}.sram'
    source = dest if dest.exists() else None
    if args.carry:
        if w == 1 or dest.exists() or dest.is_symlink():
            parser.error('--carry requires episode 2–4 and a new destination save')
        source = saves / f'week-{w - 1}.sram'
        if not source.is_file():
            parser.error(f'Previous episode save is missing: {source}')
    # The native loader, not this convenience launcher, authenticates ROMs,
    # validates SRAM, checks identity/episode, and owns atomic persistence.
    command = [str(exe), '--config', str(config), '--campaign', 'ast', '--opening-preview',
               '--episode', str(w), '--rom', str(original), '--supplement', str(supplement),
               '--identity', str(args.identity), '--avatar', str(args.avatar), '--modem', 'offline']
    if assets is not None:
        command += ['--assets', str(assets)]
    command += ['--sram', str(source)] if source is not None else ['--fresh']
    if not args.read_only:
        try:
            saves.mkdir(parents=True, exist_ok=True)
        except OSError as error:
            parser.error(f'Cannot create save directory: {error}')
        command += ['--save-out', str(dest)]
    print(f'AST episode {w}: ' + (f'loading {source}' if source else 'fresh start'), flush=True)
    print('Read-only session' if args.read_only else f'Native cartridge save: {dest}', flush=True)
    try:
        # Do not chdir or reinterpret broadcast paths supplied after --.
        result = subprocess.run(command + extra)
    except OSError as error:
        parser.exit(1, f'Could not launch Zelda3: {error}\n')
    if result.returncode:
        print(f'Zelda3 exited with status {result.returncode}. See the native diagnostic above; do not delete your save to retry.', file=sys.stderr)
    return result.returncode


if __name__ == '__main__':
    sys.exit(main())
