#!/usr/bin/env python3
"""Mandatory full/base gate from a verified Git source export, without a clone.

Use a manifest obtained from the candidate's Git object metadata, never a
manifest inferred from an unverified export. Report provenance is explicit;
verify_gate_report.py can independently check it against the committed tree.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import subprocess
import sys
import tempfile
import time
import zipfile

# The export allowlist must be known before importing authenticated modules.
A_PROBES = ('original_overworld_loading_reconcile_probe', 'original_overworld_transition_probe',
            'original_overworld_scroll_transition_probe', 'original_overworld_entrance_probe',
            'original_overworld_reentry_reconcile_probe', 'original_overworld_actor_probe', 'original_custom_actor_probe', 'original_buzzblob_active_probe', 'original_weather_route_chain_probe', 'original_witch_idle_probe', 'original_ledge_hop_probe', 'original_oam_prep_probe', 'original_crab_active_probe', 'original_palette_rows_probe', 'original_vertical_hop_probe', 'original_swimming_probe', 'original_waterfall_probe', 'original_room_actor_prep_probe','original_fairy_movement_probe','original_fairy_active_probe','original_cached_exit_probe','original_waterdrop_probe','original_potion_prep_probe','original_potion_active_probe','original_armos_active_probe','original_octorok_prep_probe','original_octorok_active_probe','original_no_prize_death_probe','original_intraroom_stairs_probe','original_spiral_stairs_probe','original_locked_door_probe','original_interroom_stairs_probe','original_falling_transition_probe','original_room_puzzle_probe','original_sword_door_probe','original_boss_return_probe','original_floor_hud_probe','original_boss_prize_tag_probe')
A_WRAPPED = ('original_overworld_loading_reconcile_probe', 'original_overworld_reentry_reconcile_probe','original_spiral_stairs_probe','original_locked_door_probe','original_interroom_stairs_probe','original_falling_transition_probe','original_room_puzzle_probe','original_sword_door_probe','original_boss_return_probe','original_boss_prize_tag_probe')

SOURCE_DIRS = ('assets', 'other', 'snes', 'src', 'third_party')
PROBES = ('original_overworld_properties_probe', 'original_overworld_exit_probe',
          'original_overworld_map_probe', 'original_overworld_collision_probe',
          'original_overworld_scroll_probe', 'compare_probe') + A_PROBES
TEST_FILES = frozenset(name + '.c' for name in PROBES) | frozenset((
    'input-hashes.json', 'ast81-regression.csv', 'run_export_gate.py',
    'full_gate_cases.py', 'matching_control.py', 'pristine_control.py',
    'verification_integrity.py', 'track_a_gate.py'))


def require(ok, message):
    if not ok:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def git_hash(kind, data):
    return hashlib.sha1(f'{kind} {len(data)}\0'.encode() + data).hexdigest()


def valid_oid(value):
    return isinstance(value, str) and re.fullmatch('[0-9a-f]{40}', value) is not None


def hash_tree(files, executables):
    """Reconstruct a Git tree object ID from relative paths and blob IDs."""
    children = {}
    for path, oid in files.items():
        first, _, tail = path.partition('/')
        children.setdefault(first, {})[tail] = oid
    entries = []
    for name, group in children.items():
        if '' in group:
            require(len(group) == 1, 'Conflicting export file and directory')
            entries.append((name, b'100755' if name in executables else b'100644', group['']))
        else:
            oid = hash_tree(group, {p[len(name)+1:] for p in executables if p.startswith(name + '/')})
            entries.append((name + '/', b'40000', oid))
    data = b''.join(mode + b' ' + name.rstrip('/').encode() + b'\0' + bytes.fromhex(oid)
                    for name, mode, oid in sorted(entries, key=lambda row: row[0].encode()))
    return git_hash('tree', data)


def copy_verified(source, src, tests, manifest, report):
    """Copy only authenticated paths; do not trust additional local files."""
    require(valid_oid(manifest['commit']) and valid_oid(manifest['tree']), 'Invalid candidate commit/tree')
    require(set(manifest['source_trees']) == set(SOURCE_DIRS), 'Missing engine directory tree')
    files = manifest['files']
    executable = set(manifest.get('executables', []))
    required_tests = {'tests/ast/' + name for name in TEST_FILES}
    require(required_tests <= set(files), 'Missing mandatory test blob identities')
    source_hashes = {}
    for directory in SOURCE_DIRS:
        prefix = directory + '/'
        entries = {name[len(prefix):]: oid for name, oid in files.items() if name.startswith(prefix)}
        require(bool(entries), 'Missing source entries: ' + directory)
        require(hash_tree(entries, {p[len(prefix):] for p in executable if p.startswith(prefix)})
                == manifest['source_trees'][directory], 'Source tree differs: ' + directory)
    for name, oid in files.items():
        if not (name.startswith(tuple(d + '/' for d in SOURCE_DIRS)) or name in required_tests):
            continue
        path = PurePosixPath(name)
        require(path.as_posix() == name and not path.is_absolute() and '..' not in path.parts
                and valid_oid(oid), 'Invalid export path or blob ID: ' + name)
        origin = source / name
        require(origin.resolve().is_relative_to(source) and not origin.is_symlink()
                and origin.is_file(), 'Missing/unsafe export file: ' + name)
        data = origin.read_bytes()
        require(git_hash('blob', data) == oid, 'Export blob differs: ' + name)
        if name in required_tests:
            target = tests / path.name
        else:
            target = src / name
            source_hashes[Path(name)] = sha(data)
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    report.update(source_head=manifest['commit'], source_kind='verified-export',
                  source_commit_tree=manifest['tree'], source_trees=manifest['source_trees'],
                  source_files_sha256=sha('\n'.join(f'{p.as_posix()}:{source_hashes[p]}' for p in sorted(source_hashes)).encode()),
                  test_files_scope='mandatory-inputs',
                  test_files_sha256={p.name: sha(p.read_bytes()) for p in sorted(tests.iterdir())})


def main():
    if not __debug__:
        raise SystemExit('Verification requires Python assertions; do not use -O.')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('corpus', type=Path)
    parser.add_argument('results', type=Path)
    parser.add_argument('manifest', type=Path)
    parser.add_argument('--suite', choices=('full', 'base'), default='full')
    parser.add_argument('--jobs', type=int, default=2)
    parser.add_argument('--probe-jobs', type=int, default=2, help='parallel independent world probe processes (1 = serial)')
    parser.add_argument('--pristine-upstream', type=Path)
    args = parser.parse_args()
    if args.jobs < 1 or args.probe_jobs < 1:
        parser.error('--jobs and --probe-jobs must be positive')
    source = Path(__file__).resolve().parents[2]
    corpus, out = args.corpus.resolve(), args.results.resolve()
    if out.is_relative_to(source):
        parser.error('Private results must be outside the source export')
    out.mkdir(parents=True, exist_ok=True)
    if any(out.iterdir()):
        parser.error('Use a fresh results directory')
    report = dict(suite=args.suite, mandatory_gate=args.suite == 'full', status='RUNNING', cases=[])
    started = time.monotonic()
    def save_report():
        report['elapsed_seconds'] = round(time.monotonic() - started, 3)
        (out / 'verification-report.json').write_text(json.dumps(report, indent=2) + '\n')
    def run(cmd, **kw):
        return subprocess.run(cmd, check=True, **kw)
    def capture(label, cmd, _execution=None, **kw):
        execution = _execution if _execution is not None else execute_probe(cmd, **kw)
        def record(stdout, stderr, status, returncode=None):
            for suffix, data in (('stdout', stdout), ('stderr', stderr)):
                if data is not None:
                    (out / (label + '.' + suffix)).write_bytes(data.encode() if isinstance(data, str) else data)
            case = dict(test=label, status=status, returncode=returncode, seconds=execution.seconds)
            if status != 'EXECUTED':
                case['diagnostics'] = failure_summary(stdout, stderr)
            report['cases'].append(case)
            save_report()
        try:
            r = execution.result()
        except subprocess.TimeoutExpired as e:
            record(e.stdout or b'', e.stderr or b'', 'TIMEOUT')
            raise
        record(r.stdout, r.stderr, 'FAILED' if r.returncode else 'EXECUTED', r.returncode)
        r.check_returncode()
        return r
    save_report()
    try:
        with tempfile.TemporaryDirectory() as tmp:
            t = Path(tmp)
            src, here = t / 'zelda3', t / 'tests'
            manifest_data = args.manifest.read_bytes()
            report['export_manifest_sha256'] = sha(manifest_data)
            copy_verified(source, src, here, json.loads(manifest_data), report)
            # Import only from the fresh, authenticated copy (no stale bytecode).
            sys.path.insert(0, str(here))
            from track_a_gate import PROBES as AUTH_A_PROBES, WRAPPED as AUTH_A_WRAPPED
            require(tuple(AUTH_A_PROBES) == A_PROBES and AUTH_A_WRAPPED == A_WRAPPED, 'Track A probe contract differs')
            from full_gate_cases import execute_full
            from matching_control import instrument, prepare_legacy_probe
            from pristine_control import export_upstream, install_headless_loader, extract_assets
            from verification_integrity import failure_summary, execute_probe, OrderedCapture
            (out / 'source-export-manifest.json').write_bytes(manifest_data)
            hashes = json.loads((here / 'input-hashes.json').read_text())
            report.update(expected_rom_sha256=hashes, validated_rom_sha256={},
                          compiler=subprocess.check_output(['cc', '--version'], text=True).splitlines()[0], jobs=args.jobs, probe_jobs=args.probe_jobs)
            save_report()
            inc = t / 'include'; inc.mkdir()
            (inc / 'SDL_keycode.h').write_text('typedef int SDL_Keycode;\ntypedef int SDL_Keymod;\n')
            with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as z:
                us = z.read(next(n for n in z.namelist() if '(U)' in n and n.endswith('.smc')))
                assert sha(us) == hashes['us']; report['validated_rom_sha256']['us'] = sha(us)
                (src / 'zelda3.sfc').write_bytes(us)
                for w in (range(1, 5) if args.suite == 'full' else ()):
                    orig = z.read(next(n for n in z.namelist() if f'Dai-{w}-wa' in n and n.endswith('.bs')))
                    supp = z.read(next(n for n in z.namelist() if f'(Week {w})' in n and n.endswith('.sfc')))
                    assert sha(orig) == hashes[f'original_w{w}'] and sha(supp) == hashes[f'supplement_w{w}']
                    report['validated_rom_sha256'].update({f'original_w{w}': sha(orig), f'supplement_w{w}': sha(supp)})
                    (t / f'original{w}.bs').write_bytes(orig); (t / f'supplement{w}.sfc').write_bytes(supp)
            save_report()
            run([sys.executable, 'assets/restool.py', '--extract-from-rom'], cwd=src, stdout=subprocess.DEVNULL)
            assets = src / 'zelda3_assets.dat'
            common = ['cc', '-O1', '-UNDEBUG', '-ffunction-sections', '-fdata-sections', '-I.', '-iquote', 'src', '-I' + str(inc), '-DAST57_SCRATCH_AUDIT']
            def build_objects(root, objdir, flags):
                objdir.mkdir()
                units = [str(p.relative_to(root)) for p in sorted((root / 'src').glob('*.c')) if p.name not in ('main.c', 'config.c', 'glsl_shader.c', 'opengl.c')] + [str(p.relative_to(root)) for p in sorted((root / 'snes').glob('*.c'))] + ['third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c']
                def compile_unit(pair):
                    i, unit = pair
                    obj = objdir / f'unit{i}.o'; run(flags + ['-c', unit, '-o', str(obj)], cwd=root); return str(obj)
                with ThreadPoolExecutor(max_workers=args.jobs) as pool:
                    return list(pool.map(compile_unit, enumerate(units)))
            legacy = t / 'strict_compare_probe.c'
            report['matching_instrumentation'] = dict(candidate=instrument(src), legacy_probe=prepare_legacy_probe(here, legacy))
            objs = build_objects(src, t / 'candidate-objects', common)
            base = base_assets = None
            if args.pristine_upstream:
                base = t / 'pristine'
                report['pristine_upstream'] = export_upstream(args.pristine_upstream.resolve(), base)
                report['pristine_upstream']['loader_shim_sha256'] = install_headless_loader(base)
                base_assets = extract_assets(base, us)
                report['pristine_upstream'].update(asset_pack_sha256=sha(base_assets.read_bytes()), candidate_asset_pack_sha256=sha(assets.read_bytes()))
                flags = [f for f in common if f != '-DAST57_SCRATCH_AUDIT']
                report['matching_instrumentation']['upstream'] = instrument(base)
                base_objs = build_objects(base, t / 'pristine-objects', flags)
                run(flags + ['-DBASELINE', str(legacy)] + base_objs + ['-Wl,--gc-sections', '-lm', '-o', str(t / 'pristine_compare_probe')], cwd=base)
            selected = PROBES if args.suite == 'full' else ('original_overworld_exit_probe', 'original_overworld_collision_probe', 'compare_probe')
            for name in selected:
                flags = ['-Wl,--wrap=cart_read,--wrap=cart_write'] if name in ('original_overworld_properties_probe', 'original_overworld_exit_probe') + A_WRAPPED else []
                run(common + [str(legacy if name == 'compare_probe' else here / (name + '.c'))] + objs + ['-Wl,--gc-sections', '-lm'] + flags + ['-o', str(t / name)], cwd=src)
            report['build_and_setup_seconds'] = round(time.monotonic() - started, 3)
            save_report()
            print('compiled', len(selected), 'selected probes', flush=True)
            execute_full(args, t, src, assets, out, hashes, report, OrderedCapture(capture, args.probe_jobs), save_report, here, corpus, base, base_assets)
    except BaseException as exc:
        report.update(status='FAIL', error_type=type(exc).__name__, error=str(exc)); save_report()
        raise


if __name__ == '__main__':
    main()
