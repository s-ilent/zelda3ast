#!/usr/bin/env python3
"""Replay mandatory gate validators on private captures; never execute a ROM."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import tempfile
from types import SimpleNamespace

from full_gate_cases import execute_full
from verification_integrity import OrderedCapture
from verify_gate_report import verify_export, require


class RecordedCapture:
    """Serve recorded output in the exact originally reported execution order."""
    def __init__(self, results, cases):
        self.results = results
        self.labels = [case['test'] for case in cases]
        self.cursor = 0

    def __call__(self, label, command, **kwargs):
        require(self.cursor < len(self.labels) and label == self.labels[self.cursor],
                'Recorded probe order differs: ' + label)
        require(Path(label).name == label, 'Invalid probe label: ' + label)
        def read(suffix):
            path = self.results / (label + suffix)
            require(path.is_file() and not path.is_symlink(), 'Missing/unsafe capture: ' + path.name)
            raw = path.read_bytes()
            return raw.decode('utf-8') if kwargs.get('text') else raw
        stdout = read('.stdout')
        stderr = None if kwargs.get('stderr') == subprocess.STDOUT else read('.stderr')
        self.cursor += 1
        return subprocess.CompletedProcess(command, 0, stdout, stderr)

    def finish(self):
        require(self.cursor == len(self.labels), 'Unconsumed recorded probe executions')


def compare_aggregates(original, replayed):
    expected = {p.name for p in original.glob('*.csv')}
    actual = {p.name for p in replayed.glob('*.csv')}
    require(expected == actual, 'Aggregate CSV set differs from replay')
    for name in sorted(actual):
        path = original / name
        require(not path.is_symlink() and path.read_bytes() == (replayed / name).read_bytes(),
                'Aggregate CSV differs from replay: ' + name)
    return len(actual)


def replay(results, source, manifest, corpus, candidate=None):
    results, source, manifest, corpus = (p.resolve() for p in (results, source, manifest, corpus))
    require(source == Path(__file__).resolve().parents[2], 'Run the tool from the exact candidate source export')
    commit = verify_export(results, source, manifest, candidate)
    original = json.loads((results / 'verification-report.json').read_text())
    report = copy.deepcopy(original)
    pristine = 'pristine_upstream' in original
    if pristine:
        report['pristine_upstream']['traces'] = []
    recorded = RecordedCapture(results, original['cases'])
    with tempfile.TemporaryDirectory() as temp:
        t = Path(temp)
        out = t / 'replayed'
        out.mkdir()
        args = SimpleNamespace(suite='full', pristine_upstream=pristine)
        print('Replaying recorded outputs only; no native or reference execution.', flush=True)
        execute_full(args, t, t / 'source', t / 'assets.dat', out,
                     original['expected_rom_sha256'], report, OrderedCapture(recorded, 1),
                     lambda: None, source / 'tests/ast', corpus,
                     t / 'pristine' if pristine else None, t / 'pristine-assets.dat' if pristine else None)
        recorded.finish()
        require(report['counts'] == original['counts'], 'Replayed coverage counts differ')
        if pristine:
            require(report['pristine_upstream']['traces'] == original['pristine_upstream']['traces'],
                    'Replayed pristine comparison differs')
        count = compare_aggregates(results, out)
    return commit, recorded.cursor, count


def main():
    if not __debug__:
        raise SystemExit('Replay requires Python assertions; do not use -O.')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('results', type=Path)
    parser.add_argument('manifest', type=Path, help='independently acquired Git manifest')
    parser.add_argument('corpus', type=Path, help='private corpus for restored ROM identity checks')
    parser.add_argument('--candidate', help='expected exact commit ID')
    args = parser.parse_args()
    try:
        commit, executions, aggregates = replay(args.results, Path(__file__).resolve().parents[2],
                                                args.manifest, args.corpus, args.candidate)
    except (AssertionError, ValueError, KeyError, TypeError, OSError, subprocess.CalledProcessError) as exc:
        parser.exit(1, f'Evidence replay rejected: {exc}\n')
    print(f'Replayed {executions} recorded executions and {aggregates} exact CSVs for {commit}; no ROM execution.')


if __name__ == '__main__':
    main()
