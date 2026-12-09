"""Fail-closed fixture identity checks and private probe failure summaries."""
import csv
import re
from itertools import groupby

# Explicit identities in the ordinary US exit fixture (not game data).
US_EXIT_IDS = (1,2,3,4,7,8,9,10,11,12,13,14,15,16,17,18,19,27,28,29,30,31,32,33,34,35,36,37,45,47,48,49,50,51,54,57,58,61)


def read_csv(raw):
    reader = csv.DictReader(raw.splitlines())
    assert reader.fieldnames and len(set(reader.fieldnames)) == len(reader.fieldnames), 'missing/duplicate CSV header'
    rows = list(reader)
    assert all(None not in r and None not in r.values() for r in rows), 'malformed CSV row'
    return rows


def validate_exit_identities(rows, week):
    expected = [(str(week), str(i), str(f)) for i in (range(31) if week else US_EXIT_IDS) for f in range(8)]
    assert [(r['week'], r['exit_index'], r['fixture']) for r in rows] == expected, ('exit fixture sequence', week)


def validate_room_identities(rows, week):
    groups = [(identity, list(g)) for identity,g in groupby(rows, lambda r:r['identity'])]
    assert [i for i,_ in groups] == list(map(str, range(1,8))), ('room fixture identity sequence', week)
    for identity, g in groups:
        assert all(r['week']==str(week) and r['fixture']=='2' for r in g), ('room fixture provenance', week, identity)
        assert [int(r['frame']) for r in g] == list(range(1,len(g)+1)), ('room frame sequence', week, identity)


def validate_prefix_identities(rows, week):
    assert [(r['week'],r['identity']) for r in rows] == [(str(week),str(i)) for i in range(1,8)], ('prefix fixture sequence',week)


# Only match the existing explicit memory-difference lines. The probes emit
# these in address order; a reported address is not necessarily the first
# machine instruction that caused the divergence.
MEMORY = re.compile(r'^(?:OW )?(WRAM|SRAM|VRAM|CGRAM|OAM)\s+([0-9a-fA-F]+)\s+(?:native=)?([0-9a-fA-F]+)\s+(?:reference=)?([0-9a-fA-F]+)\s*$')


def failure_summary(stdout, stderr):
    def as_text(v):
        return v.decode(errors='replace') if isinstance(v,bytes) else v or ''
    lines = as_text(stdout).splitlines()
    errors = as_text(stderr).splitlines()
    last = None
    # A probe's last row can precede a failing prefix; prefer the explicit
    # marker if one exists. Do not label a last row as the first mismatch.
    if len(lines)>1:
        try:
            rows=read_csv('\n'.join(lines))
            if rows:last=rows[-1]
        except (AssertionError, ValueError, csv.Error):
            pass
    marker=next((line for line in reversed(errors) if line.startswith(('OW_FINAL,','OW_PREFIX,','OW_GFX,','OW_PAL,','OW_ACTOR,'))),None)
    # A failing chained prefix follows a successful frame sequence. Earlier
    # permitted scratch reports must not obscure its own first difference.
    failed_prefix = bool(marker and len(marker.split(',')) == 16 and
                         any(marker.split(',')[i] != '0' for i in (5,7,8,9,10)))
    first = {}
    for line in errors:
        if failed_prefix and not line.startswith('OW '):continue
        m=MEMORY.fullmatch(line)
        if m:
            region,offset,native,reference=m.groups()
            first.setdefault(region,dict(offset=offset,native=native,reference=reference,
                                         unit='word' if region=='VRAM' and len(native)==4 else 'byte_or_probe_unit'))
    pc=(last or {}).get('ref_pc') or (last or {}).get('actual_ref_pc')
    return dict(last_emitted_row=last, last_prefix_record=marker,
                failed_prefix=failed_prefix,first_reported_difference_by_region=first,
                last_emitted_reference_pc=pc,
                observed_reference_pc=None if failed_prefix else pc,
                expected_prefix_reference_pc={'OW_FINAL':'82852b','OW_PREFIX':'8283c3','OW_GFX':'82846a','OW_PAL':'82848f','OW_ACTOR':'8284b2'}.get(marker.split(',')[0]) if failed_prefix else None,
                stderr_tail=errors[-6:])


# The worker performs only a subprocess invocation. Report mutations, raw
# output writes and validation stay in the original deterministic order.
from concurrent.futures import ThreadPoolExecutor
from contextlib import contextmanager
from dataclasses import dataclass
import subprocess
import time


@dataclass(frozen=True)
class ProbeExecution:
    outcome: object
    seconds: float

    def result(self):
        if isinstance(self.outcome, subprocess.TimeoutExpired):
            raise self.outcome
        return self.outcome


def execute_probe(command, **kwargs):
    started = time.monotonic()
    try:
        outcome = subprocess.run(command, check=False, **kwargs)
    except subprocess.TimeoutExpired as exc:
        outcome = exc
    return ProbeExecution(outcome, round(time.monotonic() - started, 3))


class OrderedCapture:
    """Bounded independent processes; consume and record in fixture order."""
    def __init__(self, capture, jobs):
        if jobs < 1:
            raise ValueError('Probe jobs must be positive')
        self.capture = capture
        self.jobs = jobs

    def __call__(self, *args, **kwargs):
        return self.capture(*args, **kwargs)

    @contextmanager
    def batch(self, specs):
        specs = list(specs)
        labels = [label for label, _, _ in specs]
        if len(labels) != len(set(labels)):
            raise ValueError('Duplicate probe label')
        cursor = 0
        pool = ThreadPoolExecutor(max_workers=self.jobs) if self.jobs > 1 else None
        pending = {}

        def submit(index):
            if index < len(specs):
                _, command, kwargs = specs[index]
                pending[index] = pool.submit(execute_probe, command, **kwargs)

        def take(label):
            nonlocal cursor
            if cursor >= len(specs) or label != labels[cursor]:
                raise ValueError(f'Unexpected probe order: {label}; expected {labels[cursor:cursor+1]}')
            _, command, kwargs = specs[cursor]
            if pool is None:
                result = self.capture(label, command, **kwargs)
            else:
                execution = pending.pop(cursor).result()
                result = self.capture(label, command, _execution=execution, **kwargs)
            cursor += 1
            return result

        try:
            if pool is not None:
                for index in range(len(specs)):
                    submit(index)
            yield take
            if cursor != len(specs):
                raise ValueError(f'Unconsumed probes: {labels[cursor:]}')
        finally:
            if pool is not None:
                # Never let workers outlive the temporary ROM/build directory.
                pool.shutdown(wait=True, cancel_futures=True)
