#!/usr/bin/env python3
"""Check a private mandatory gate report against a committed Git candidate.

This is an evidence consistency check, not a ROM execution or an attestation.
It must never be used in place of running the mandatory gate.
"""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

SOURCE_ROOTS = ('src/', 'snes/', 'third_party/', 'assets/', 'other/')
TEST_SUFFIXES = ('.py', '.c', '.h', '.json', '.csv')
COUNTS = dict(room_frames=13723, exit_cases=1296, property_cases=28,
              traces=10, map_cases=33528, collision_cases=201504,
              scroll_cases=64032)
REQUIRED_CASES = (
    {f'overworld-{kind}-w{w}' for kind in ('exit', 'collision') for w in range(5)}
    | {f'overworld-{kind}-w{w}' for kind in ('scroll', 'map', 'properties') for w in range(1, 5)}
    | {'us-native.raw', 'us-diff.raw'}
    | {f'restored-w{w}-{fixture}' for w in range(1, 5) for fixture in ('cold', 'carry')}
)
from track_a_gate import COUNTS as A_COUNTS, REQUIRED_CASES as A_CASES
COUNTS.update(A_COUNTS)
REQUIRED_CASES |= A_CASES
from full_gate_cases import SWORD_COUNTS, SWORD_CASES
COUNTS.update(SWORD_COUNTS)
REQUIRED_CASES |= SWORD_CASES
ROM_KEYS = {'us'} | {f'{kind}_w{w}' for kind in ('original', 'supplement', 'restored') for w in range(1, 5)}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def git(repo, *args):
    return subprocess.check_output(['git', '--no-replace-objects', '-C', str(repo), *args])


def committed_inputs(repo, ref, test_names=None):
    """Read candidate blobs, never the working directory or index."""
    commit = git(repo, 'rev-parse', '--verify', '--end-of-options', ref + '^{commit}').decode().strip()
    source, tests, contents = {}, {}, {}
    for entry in git(repo, 'ls-tree', '-r', '-z', commit).split(b'\0'):
        if not entry:
            continue
        meta, name = entry.split(b'\t', 1)
        mode, kind, oid = meta.decode().split()
        path = name.decode()
        source_file = path.startswith(SOURCE_ROOTS)
        test_file = (path.startswith('tests/ast/') and '/' not in path[len('tests/ast/'):]
                     and Path(path).suffix in TEST_SUFFIXES
                     and (test_names is None or Path(path).name in test_names))
        if not (source_file or test_file):
            continue
        require(kind == 'blob' and mode in ('100644', '100755'),
                'Unsupported candidate input mode: ' + path)
        data = git(repo, 'cat-file', 'blob', oid)
        if source_file:
            source[Path(path)] = sha(data)
        if test_file:
            tests[Path(path).name] = sha(data)
            if Path(path).name in ('input-hashes.json', 'ast81-regression.csv'):
                contents[Path(path).name] = data
    require(bool(source) and bool(tests), 'Candidate source/test tree is incomplete')
    fingerprint = sha('\n'.join(f'{p.as_posix()}:{source[p]}' for p in sorted(source)).encode())
    return commit, fingerprint, tests, contents


def verify_export_manifest(results, repo, commit, report, test_names):
    raw = (results / 'source-export-manifest.json').read_bytes()
    require(sha(raw) == report.get('export_manifest_sha256'), 'Export manifest hash differs')
    manifest = json.loads(raw)
    tree = git(repo, 'rev-parse', commit + '^{tree}').decode().strip()
    source_trees = {root[:-1]: git(repo, 'rev-parse', commit + ':' + root[:-1]).decode().strip()
                    for root in SOURCE_ROOTS}
    require(manifest['commit'] == commit and manifest['tree'] == report.get('source_commit_tree') == tree,
            'Export commit/tree differs from candidate')
    require(manifest['source_trees'] == report.get('source_trees') == source_trees,
            'Export source trees differ from candidate')
    files, executable = {}, set()
    tests = {'tests/ast/' + name for name in test_names}
    def relevant(path):
        return path.startswith(SOURCE_ROOTS) or path in tests
    for entry in git(repo, 'ls-tree', '-r', '-z', commit).split(b'\0'):
        if not entry:
            continue
        meta, name = entry.split(b'\t', 1)
        mode, kind, oid = meta.decode().split()
        path = name.decode()
        if relevant(path):
            require(kind == 'blob' and mode in ('100644', '100755'), 'Unsupported export input mode')
            files[path] = oid
            if mode == '100755':
                executable.add(path)
    require({path: oid for path, oid in manifest['files'].items() if relevant(path)} == files,
            'Export blob identities differ from candidate')
    require({path for path in manifest.get('executables', []) if relevant(path)} == executable,
            'Export executable modes differ from candidate')


def verify(results, repo, ref='HEAD'):
    report = json.loads((results / 'verification-report.json').read_text())
    require(report.get('suite') == 'full' and report.get('mandatory_gate') is True
            and report.get('status') == 'PASS', 'Not a completed passing mandatory full gate')
    test_names = None
    if report.get('source_kind') == 'verified-export':
        from run_export_gate import TEST_FILES
        require(report.get('test_files_scope') == 'mandatory-inputs', 'Missing export test scope')
        test_names = TEST_FILES
    else:
        require(report.get('source_kind') is None and report.get('test_files_scope') is None,
                'Unknown gate evidence source/scope')
    commit, fingerprint, tests, contents = committed_inputs(repo, ref, test_names)
    require(report.get('source_head') == commit, 'Report HEAD differs from candidate commit')
    require(report.get('source_files_sha256') == fingerprint, 'Source fingerprint differs from committed candidate')
    require(report.get('test_files_sha256') == tests, 'Test fingerprints differ from committed candidate')
    if test_names is not None:
        require(set(tests) == set(test_names), 'Missing committed mandatory test files')
        verify_export_manifest(results, repo, commit, report, test_names)
    validate_evidence(results, report, contents)
    return commit


def validate_evidence(results, report, contents):
    """Apply exactly the same coverage and control checks to either input mode."""
    expected = json.loads(contents['input-hashes.json'])
    require(report.get('expected_rom_sha256') == expected, 'ROM manifest differs from candidate')
    require(report.get('validated_rom_sha256') == {key: expected[key] for key in ROM_KEYS},
            'Missing or incorrect validated ROM hashes')
    require(report.get('counts') == COUNTS, 'Mandatory coverage counts differ; inspect gate contract')
    cases = report.get('cases', [])
    labels = [c['test'] for c in cases]
    optional = {'pristine-us-native.raw', 'pristine-us-diff.raw'} if 'pristine_upstream' in report else set()
    require(len(labels) == len(set(labels)) and set(labels) == REQUIRED_CASES | optional,
            'Missing, duplicate or unexpected probe executions')
    require(all(c.get('status') == 'EXECUTED' and c.get('returncode') == 0 for c in cases),
            'A mandatory probe process did not complete successfully')
    require(set(report.get('matching_instrumentation', {})) >= {'candidate', 'legacy_probe'},
            'Missing strict ALTTP matching instrumentation evidence')
    controls = {r['test']: r['control_sha256'] for r in csv.DictReader(contents['ast81-regression.csv'].decode().splitlines())}
    with (results / 'ast83-regression.csv').open(newline='') as file:
        traces = list(csv.DictReader(file))
    require(len(traces) == 10 and {r['test'] for r in traces} == set(controls), 'Missing or duplicate compatibility traces')
    for row in traces:
        name = row['test']
        label = name if name.startswith('us-') else name.replace('smoke-', 'restored-w').removesuffix('.csv')
        require(row['result'] == 'PASS' and row['candidate_sha256'] == row['control_sha256'] == controls[name],
                'Retained compatibility comparison failed: ' + name)
        require(sha((results / (label + '.stdout')).read_bytes()) == controls[name],
                'Raw compatibility trace hash differs: ' + name)
        if optional and name.startswith('us-'):
            require(sha((results / ('pristine-' + label + '.stdout')).read_bytes()) == controls[name],
                    'Raw pristine control hash differs: ' + name)


def verify_export(results, source, manifest_path, candidate=None):
    """Authenticate a source export against independently acquired Git metadata.

    Never treat the report's own manifest as a trust anchor. The caller must
    obtain the supplied manifest from the candidate's Git object metadata.
    This checks evidence consistency only; it does not execute the ROMs.
    """
    from run_export_gate import copy_verified, TEST_FILES
    report = json.loads((results / 'verification-report.json').read_text())
    require(report.get('suite') == 'full' and report.get('mandatory_gate') is True
            and report.get('status') == 'PASS', 'Not a completed passing mandatory full gate')
    require(report.get('source_kind') == 'verified-export'
            and report.get('test_files_scope') == 'mandatory-inputs',
            'Not a verified-export mandatory report')
    evidence_path = results / 'source-export-manifest.json'
    require(manifest_path.resolve() != evidence_path.resolve(),
            'Supply an independently acquired manifest, not the report manifest')
    raw = evidence_path.read_bytes()
    require(sha(raw) == report.get('export_manifest_sha256'), 'Export manifest hash differs')
    manifest = json.loads(manifest_path.read_bytes())
    require(json.loads(raw) == manifest, 'Evidence manifest differs from supplied manifest')
    commit = manifest['commit']
    if candidate is not None:
        require(candidate == commit, 'Manifest commit differs from requested candidate')
    # Recompute every required blob and all five engine trees from source bytes.
    with tempfile.TemporaryDirectory() as temp:
        t = Path(temp)
        authenticated = {}
        copy_verified(source.resolve(), t / 'source', t / 'tests', manifest, authenticated)
        for key in ('source_head', 'source_commit_tree', 'source_trees',
                    'source_files_sha256', 'test_files_sha256'):
            require(report.get(key) == authenticated[key],
                    'Report differs from authenticated export: ' + key)
        require(set(authenticated['test_files_sha256']) == set(TEST_FILES),
                'Missing committed mandatory test files')
        contents = {name: (t / 'tests' / name).read_bytes()
                    for name in ('input-hashes.json', 'ast81-regression.csv')}
        validate_evidence(results, report, contents)
    return commit


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('results', type=Path)
    parser.add_argument('--repo', type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument('--candidate', help='Git ref, or exact commit ID with --export-manifest (default HEAD for Git)')
    parser.add_argument('--export-manifest', type=Path,
                        help='independently obtained Git object manifest; --repo points to source export')
    args = parser.parse_args()
    try:
        commit = (verify_export(args.results, args.repo, args.export_manifest, args.candidate)
                  if args.export_manifest else verify(args.results, args.repo, args.candidate or 'HEAD'))
    except (ValueError, KeyError, TypeError, OSError, subprocess.CalledProcessError) as exc:
        parser.exit(1, f'Gate evidence rejected: {exc}\n')
    print(f'Gate evidence consistent with {commit}; not an independent ROM verification.')


if __name__ == '__main__':
    main()
