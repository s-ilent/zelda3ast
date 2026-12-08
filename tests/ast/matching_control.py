"""Exercise the original snesrev matcher with its own reference playthroughs.

Instrumentation is applied only in private temporary build copies. The upstream
normalizations and the native/reference advance operations are left unchanged.
"""
import hashlib
import re
import struct
import subprocess

from pristine_control import UPSTREAM_COMMIT, first_trace_difference


def sha(data):
    return hashlib.sha256(data).hexdigest()


def instrument(root):
    path = root / 'src/zelda_cpu_infra.c'
    original = path.read_bytes()
    source = original.decode().replace('\r\n', '\n')
    # Both upstream and the AST fork have these exact call sites. Only the
    # retry/recovery path is short-circuited, never the comparison itself.
    anchor = 'static bool g_fail;'
    pre = '    printf("early fail\\n");'
    post = '  if (g_fail) {\n    g_fail = false;'
    success = '  // Compare both snapshots\n  VerifySnapshotsEq(&g_snapshot_mine, &g_snapshot_theirs, &g_snapshot_before);'
    for text in (anchor, pre, post, success):
        if source.count(text) != 1:
            raise ValueError('Matcher instrumentation anchor changed: ' + text)
    source = source.replace(anchor, anchor + '\nunsigned AstTestMatchedFrames;')
    source = source.replace(pre, '    fprintf(stderr, "MATCH_FAIL,pre,%u\\n", AstTestMatchedFrames + 1);\n    abort();\n' + pre)
    source = source.replace(post, '  if (g_fail) {\n    fprintf(stderr, "MATCH_FAIL,post,%u\\n", AstTestMatchedFrames + 1);\n    abort();\n    g_fail = false;')
    source = source.replace(success, success + '\n  if (!g_fail) ++AstTestMatchedFrames;')
    path.write_text(source)
    return dict(original_sha256=sha(original), instrumented_sha256=sha(path.read_bytes()))


def prepare_legacy_probe(here, destination):
    original = (here / 'compare_probe.c').read_bytes()
    source = original.decode()
    anchor = '      ZeldaRunFrame(0);'
    if source.count(anchor) != 1:
        raise ValueError('Legacy compare probe instrumentation anchor changed')
    source = 'extern unsigned AstTestMatchedFrames;\n' + source.replace(
        anchor, anchor + '\n      if (getenv("AST53_US_COMPARE")) assert(AstTestMatchedFrames == (unsigned)i + 1);')
    destination.write_text(source)
    return dict(original_sha256=sha(original), instrumented_sha256=sha(destination.read_bytes()))


def install_recordings(upstream, roots):
    """Copy only pinned upstream recordings, not current local save files."""
    def git(*args):
        return subprocess.check_output(['git', '--no-replace-objects', '-C', str(upstream), *args])
    names = git('ls-tree', '-r', '--name-only', UPSTREAM_COMMIT, 'saves/ref').decode().splitlines()
    chapters = {}
    for name in names:
        match = re.fullmatch(r'saves/ref/Chapter (\d+) - [^/]+\.sav', name)
        if not match:
            raise ValueError('Unexpected upstream recording name')
        chapter = int(match[1])
        if chapter in chapters:
            raise ValueError('Duplicate chapter')
        data = git('show', UPSTREAM_COMMIT + ':' + name)
        version, frames, logsize, inputs, delay, flags, snapshot, pos = struct.unpack_from('<8I', data)
        if version != 1 or not frames or flags not in (0, 1) or pos or len(data) != 32 + logsize + snapshot * (1 + flags):
            raise ValueError('Unexpected upstream recording header: ' + name)
        chapters[chapter] = dict(name=name, frames=frames, sha256=sha(data), base_snapshot=bool(flags))
        for root in roots:
            p = root / name
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(data)
    if sorted(chapters) != list(range(1, 14)):
        raise ValueError('Missing upstream recordings')
    return chapters


def validate_trace(raw, frames):
    lines = raw.decode().splitlines()
    rows = [line for line in lines if line.startswith('MATCH,')]
    if len(rows) != frames:
        raise ValueError(f'Expected {frames} matched frames, got {len(rows)}')
    for number, row in enumerate(rows, 1):
        if not re.fullmatch(r'MATCH,\d+,\d+,[0-9a-f]{6},[0-9a-f]{2},[0-9a-f]{2},[0-9a-f]{8}', row):
            raise ValueError('Malformed matching row')
        fields = row.split(',')
        if int(fields[1]) != number or int(fields[2]) != number:
            raise ValueError('Missing, duplicated or skipped matcher callback')
    return rows


def execute(candidate, base, src, upstream_src, assets, base_assets, chapters, limit, selected, report, capture, save_report):
    results = report['matching_results'] = []
    for chapter in selected:
        recording = chapters[chapter]
        frames = min(limit, recording['frames']) if limit else recording['frames']
        row = dict(chapter=chapter, frames=frames, recording_frames=recording['frames'], recording_sha256=recording['sha256'], complete=frames==recording['frames'], status='RUNNING')
        results.append(row); save_report()
        try:
            traces = []
            for exe, root, pack, side in ((base, upstream_src, base_assets, 'upstream'), (candidate, src, assets, 'candidate')):
                r = capture(f'matching-{chapter:02}-{side}', [str(exe), str(root/'zelda3.sfc'), str(pack), str(chapter), str(frames)], cwd=root, capture_output=True, timeout=900)
                rows = validate_trace(r.stdout, frames)
                traces.append('\n'.join(rows).encode())
            row.update(upstream_trace_sha256=sha(traces[0]), candidate_trace_sha256=sha(traces[1]))
            if traces[0] != traces[1]:
                row['first_difference'] = first_trace_difference(traces[1], traces[0])
                raise ValueError('Candidate and upstream matching traces differ')
            row['status'] = 'PASS'
        except Exception:
            row['status'] = 'FAIL'; save_report(); raise
        save_report()
        print('upstream matching chapter', chapter, frames, 'frames PASS', flush=True)
    return results
