#!/usr/bin/env python3
"""Private release verification: mandatory and snesrev matching gates first."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import time

from verify_gate_report import COUNTS, REQUIRED_CASES


def stages(extended=False, complete=False):
    # Always fail closed on the primary gates before running diagnostics.
    result = [('full', 'full', ()),
              ('matching', 'matching', ('--matching-frames', '0' if complete else '600')),
              ('restored-matching', 'restored-matching', ())]
    if extended:
        result.extend([('historical', 'historical', ()), ('reference', 'reference', ()),
                       ('restored-controls', 'restored-controls', ()), ('audits', 'audits', ()),
                       ('replay-room-exit', 'replay', ('--scenario', 'room-exit')),
                       ('replay-movement', 'replay', ('--scenario', 'movement'))])
    return result


def validate_report(report, suite, expected_source=None):
    if report.get('suite') != suite or report.get('status') != 'PASS':
        raise ValueError('Missing or unsuccessful child verification report: ' + suite)
    if expected_source is not None and suite != 'audits' and report.get('source_files_sha256') != expected_source:
        raise ValueError('Source changed between verification stages: ' + suite)
    if suite == 'full':
        if report.get('mandatory_gate') is not True or report.get('counts') != COUNTS:
            raise ValueError('Incomplete mandatory gate')
        cases = report.get('cases', [])
        pristine_names = {'us-native.raw', 'us-diff.raw'}
        required = REQUIRED_CASES | {'pristine-' + name for name in pristine_names}
        labels = [row.get('test') for row in cases]
        if len(labels) != len(required) or set(labels) != required or any(
                row.get('status') != 'EXECUTED' or row.get('returncode') != 0 for row in cases):
            raise ValueError('Incomplete mandatory or pristine executions')
        traces = report.get('pristine_upstream', {}).get('traces', [])
        if len(traces) != len(pristine_names) or {row.get('test') for row in traces} != pristine_names:
            raise ValueError('Missing pristine upstream control traces')
        for row in traces:
            digest = row.get('upstream_sha256')
            if (row.get('status') != 'PASS' or not isinstance(digest, str)
                    or len(digest) != 64 or any(c not in '0123456789abcdef' for c in digest)
                    or digest != row.get('candidate_sha256') or digest != row.get('retained_sha256')
                    or 'first_difference' not in row or row['first_difference'] is not None):
                raise ValueError('Pristine upstream control trace mismatch')
        if not report.get('source_files_sha256'):
            raise ValueError('Missing source fingerprint')
    if suite == 'matching':
        rows = report.get('matching_results', [])
        if [r.get('chapter') for r in rows] != list(range(1, 14)) or any(r.get('status') != 'PASS' or r.get('frames', 0) <= 0 for r in rows):
            raise ValueError('Incomplete upstream chapter matching coverage')
    if suite == 'restored-matching':
        rows = report.get('restored_matching_results', [])
        expected = [(week,segment) for week in range(1,5) for segment in ('pre-logo','post-logo')]
        if [(r.get('week'),r.get('segment')) for r in rows] != expected:
            raise ValueError('Incomplete restored matching fixtures')
        for row in rows:
            frames = 4 if row['segment']=='post-logo' else 1
            if row.get('status') != 'PASS' or row.get('matched_frames') != frames or row.get('input_replay_frames') != frames or any(row.get(fault) != 'REJECTED' for fault in ('corrupt','boundary')):
                raise ValueError('Incomplete restored matching coverage')
        if report.get('counts') != dict(fixtures=8, matched_frames=20, negative_controls=16, input_replay_frames=20):
            raise ValueError('Incorrect restored matching counts')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('corpus', type=Path)
    p.add_argument('results', type=Path)
    p.add_argument('--pristine-upstream', type=Path, required=True)
    p.add_argument('--jobs', type=int, default=2)
    p.add_argument('--probe-jobs', type=int, default=2, help='parallel independent world probe processes (1 = serial)')
    p.add_argument('--extended', action='store_true', help='also run historical, reference, restoration, audit and both replay suites')
    p.add_argument('--complete-chapters', action='store_true', help='match all recorded frames instead of 600 per chapter')
    a = p.parse_args()
    if not __debug__ or a.jobs < 1 or a.probe_jobs < 1:
        p.error('Assertions enabled and positive --jobs and --probe-jobs required')
    here = Path(__file__).resolve().parent
    out = a.results.resolve()
    if out.is_relative_to(here.parents[1]):
        p.error('Private output must be outside checkout')
    out.mkdir(parents=True, exist_ok=True)
    if any(out.iterdir()):
        p.error('Use a fresh results directory')
    start = time.monotonic()
    plan = stages(a.extended, a.complete_chapters)
    report = dict(status='RUNNING', extended=a.extended, complete_chapters=a.complete_chapters,
                  stages=[dict(name=name, suite=suite, status='PENDING') for name, suite, _ in plan])
    def save():
        report['elapsed_seconds'] = round(time.monotonic()-start, 3)
        (out/'release-report.json').write_text(json.dumps(report, indent=2)+'\n')
    save()
    source = None
    tests = None
    for entry, (name, suite, options) in zip(report['stages'], plan, strict=True):
        entry['status'] = 'RUNNING'; save()
        cmd = [sys.executable, str(here/'run_overworld_compare.py'), str(a.corpus.resolve()), str(out/name), '--suite', suite, '--jobs', str(a.jobs), *options]
        if suite == 'full':
            cmd += ['--probe-jobs', str(a.probe_jobs)]
        if suite in ('full', 'matching', 'reference'):
            cmd += ['--pristine-upstream', str(a.pristine_upstream.resolve())]
        print('Release verification:', name, flush=True)
        try:
            with (out/(name+'.log')).open('w') as log:
                result = subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, check=False)
            entry['returncode'] = result.returncode
            if result.returncode:
                raise ValueError('Child verification failed')
            child = json.loads((out/name/'verification-report.json').read_text())
            validate_report(child, suite, source)
            if suite == 'full':
                source = child['source_files_sha256']; tests = child['test_files_sha256']
                report['source_files_sha256'] = source
            if suite != 'audits' and child.get('test_files_sha256') != tests:
                raise ValueError('Test files changed between verification stages')
            if suite == 'matching':
                rows = child['matching_results']
                if a.complete_chapters:
                    if not all(r.get('complete') and r['frames']==r['recording_frames'] for r in rows):
                        raise ValueError('Incomplete chapter matching')
                elif any(r['frames'] != 600 for r in rows):
                    raise ValueError('Incomplete chapter prefix matching')
            entry.update(status='PASS', counts=child.get('counts'), elapsed_seconds=child.get('elapsed_seconds'))
        except (ValueError, OSError, KeyError) as exc:
            entry.update(status='FAIL', error=str(exc)); report['status']='FAIL';save()
            print('Release verification failed:', name, 'see private log', flush=True)
            return 1
        save()
    report['status']='PASS';save()
    print('Release verification PASS', flush=True)
    return 0


if __name__ == '__main__':
    sys.exit(main())
