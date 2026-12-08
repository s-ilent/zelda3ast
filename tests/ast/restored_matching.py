"""Restored AST matching through the shared native host dispatch callback."""
import hashlib
import re
import signal
import subprocess
import zipfile


def validate(raw, week, segment, input_replay=False):
    if segment not in ('pre-logo','post-logo') or week not in range(1,5):
        raise ValueError('Invalid restored fixture identity')
    rows = raw.decode().splitlines()
    frames = 4 if segment == 'post-logo' else 1
    seed = [line for line in rows if line.startswith('SEED,')]
    matched = [line for line in rows if line.startswith('AST_MATCH,')]
    if len(seed) != 1 or len(matched) != frames:
        raise ValueError('Missing seed or matched host frames')
    if not re.fullmatch(fr'SEED,{week},{segment},[1-9][0-9]*,808088', seed[0]):
        raise ValueError('Incorrect seed boundary')
    expected = [(7, '01','01')] if segment == 'pre-logo' else [(7,'01','03'),(17 if week == 1 else 18,'01','04'),(17,'01','05'),(13,'02','06')]
    for i, (count, sub, subsub) in enumerate(expected, 1):
        if matched[i-1] != f'AST_MATCH,{week},{segment},{i},{i},6,{count},808088,00,{sub},{subsub}':
            raise ValueError('Incorrect host callback or restored frame boundary')
    inputs = [line for line in rows if line.startswith('INPUT_STATE,')]
    if len(inputs) != (frames if input_replay else 0):
        raise ValueError('Incorrect StateRecorder observations')
    for i, line in enumerate(inputs, 1):
        expected_input = ('0080','0020','0000','0040')[i-1]
        if not re.fullmatch(fr'INPUT_STATE,{i},{expected_input}(,[0-9a-f]{{8}}){{5}}',line):
            raise ValueError('Incorrect replay input/state observation')
    return frames


def validate_failure(raw, returncode, week, segment, fault):
    frames = 4 if segment == 'post-logo' else 1
    status, pc = (1,'808088') if fault == 'corrupt' else ((9,'a48371') if segment=='post-logo' else (7,'a88000'))
    lines = [line for line in raw.decode().splitlines() if line.startswith('AST_MATCH_FAIL,')]
    if returncode != -signal.SIGABRT or len(lines) != 1:
        raise ValueError('Negative control did not abort in matcher')
    expected = f'AST_MATCH_FAIL,{frames+1},{status},{pc},'
    if not lines[0].startswith(expected):
        raise ValueError('Wrong negative-control boundary')
    counts = lines[0][len(expected):].split(',')
    if len(counts) != 10 or not all(re.fullmatch(r'[0-9]+',n) and re.fullmatch(r'[0-9a-f]{8}',a) for n,a in zip(counts[::2],counts[1::2])):
        raise ValueError('Malformed matcher diagnostic')
    if fault == 'corrupt' and int(counts[0]) != (14 if segment == 'post-logo' else 8):
        raise ValueError('Wrong corrupted WRAM count')
    if any(n != '0' or a != 'ffffffff' for n,a in zip(counts[2::2],counts[3::2])):
        raise ValueError('Unexpected additional region differences')


def execute(exe, tmp, assets, corpus, hashes, report, capture, save_report, out):
    results = report['restored_matching_results'] = []
    for week in range(1,5):
        key = f'restored_w{week}'
        with zipfile.ZipFile(corpus/f'ast{week}.zip') as z:
            members = [n for n in z.namelist() if n.endswith('.smc')]
            if len(members) != 1:
                raise ValueError('Ambiguous restored ROM member')
            data = z.read(members[0]); data = data[len(data)%32768:]
        if hashlib.sha256(data).hexdigest() != hashes[key]:
            raise ValueError('Restored ROM hash mismatch')
        report['validated_rom_sha256'][key] = hashes[key]
        rom = tmp/f'{key}.sfc'; rom.write_bytes(data)
        for segment in ('pre-logo', 'post-logo'):
            label = f'restored-match-w{week}-{segment}'
            args = [str(exe), str(rom), str(assets), segment]
            first = capture(label, args+['normal'], capture_output=True, timeout=90)
            frames = validate(first.stdout, week, segment)
            repeat = capture(label+'-repeat', args+['normal'], capture_output=True, timeout=90)
            if repeat.stdout != first.stdout:
                raise ValueError('Nondeterministic restored matching trace')
            row = dict(week=week, segment=segment, matched_frames=frames,
                       trace_sha256=hashlib.sha256(first.stdout).hexdigest(), status='RUNNING')
            results.append(row); save_report()
            log = out/(label+'.input-log')
            recorded = capture(label+'-record', args+['record',str(log)], capture_output=True, timeout=90)
            replayed = capture(label+'-replay', args+['replay',str(log)], capture_output=True, timeout=90)
            if validate(recorded.stdout,week,segment,True) != frames or recorded.stdout != replayed.stdout or log.read_bytes() != bytes.fromhex('70' if segment=='pre-logo' else '7051705161'):
                raise ValueError('StateRecorder input-only replay diverged')
            row['input_replay_frames'] = frames
            row['input_log_sha256'] = hashlib.sha256(log.read_bytes()).hexdigest()
            save_report()
            # Require the intended first failure, not an unrelated crash.
            for fault in ('corrupt','boundary'):
                r = subprocess.run(args+[fault], capture_output=True, timeout=90)
                (out/(label+'-'+fault+'.stdout')).write_bytes(r.stdout)
                (out/(label+'-'+fault+'.stderr')).write_bytes(r.stderr)
                validate_failure(r.stderr,r.returncode,week,segment,fault)
                if validate(r.stdout,week,segment) != frames:
                    raise ValueError('Negative control did not match preceding frames')
                row[fault] = 'REJECTED'; save_report()
            row['status']='PASS'; save_report()
        print('restored shared matcher week',week,'PASS',flush=True)
    return results
