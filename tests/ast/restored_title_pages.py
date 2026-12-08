"""Bounded restored title-page graphics/input checks; SPC transfers are reference-only."""
import csv
import hashlib
import io
import re
import zipfile

FIELDS = 'week policy step page pc event phase brightness polls skip_flag input checks wram_raw'.split()


def expected_events(policy):
    if not 1 <= policy <= 16:
        raise ValueError('Invalid title policy')
    bit = 1 << (policy-5) if policy >= 5 else 0
    second = policy in (2, 3) or bool(bit and not bit & 0x0f0f)
    first_count = 48 if second or policy == 4 else 2
    for page in range(1, 3 if second else 2):
        bank = 0xc10000 if page == 1 else 0xc30000
        delta = 0 if page == 1 else 0x17
        count = first_count if page == 1 else 2
        skip = not second or page == 2
        def event(pc, name, phase, brightness, polls=0, flag=0, inp=None):
            return (page, f'{pc:06x}', name, phase, brightness, polls, flag, inp)
        for pc, name in [(0xf125,'setup'),(0xf16b,'map-palette'),(0xf190,'first-tiles')]:
            yield event(bank+pc,name,0,0)
        if page == 1:
            yield event(0xc1f1a2,'bank1-reference-only',0,0)
        yield event(bank+0xf1aa-delta,'before-overlay',0,0)
        for n in range(15):
            yield event(bank+0xf1c0-delta,'reveal-before',1,n)
            yield event(bank+0xf1c3-delta,'reveal-after',2 if n==14 else 1,n+1)
        for n in range(count):
            if page == 2:
                inp = 0x108 if n else (0x80 if policy == 3 else bit)
            elif policy == 3:
                inp = 0x80
            elif policy >= 5:
                inp = bit if n else 0
            else:
                inp = 0x108 if skip and n==count-1 else 0
            yield event(bank+0xf1e7-delta,'poll-before',2,15,n,0,inp)
            if not (skip and n == count-1):
                yield event(bank+0xf1f0-delta,'poll-no-button',3 if n==47 else 2,15,n+1)
        yield event(bank+0xf1fb-delta,'poll-complete',3,15,count,int(skip))
        for n in range(15,0,-1):
            yield event(bank+0xf209-delta,'fade-after',3 if n>1 else 5 if skip else 4,n,count,int(skip))
        if not skip:
            yield event(0xc3f000,'timeout',4,1,count)
        else:
            yield event(bank+0xf22d-delta,'skip',5,1,count,1)
            yield event(bank+0xf23f-delta,'bank2-reference-only',5,1,count,1)
            yield event(0xa88690,'resume-intro',6,1,count,0)


def validate(raw, stderr, week, policy):
    if not 1 <= week <= 4:
        raise ValueError('Invalid episode')
    reader = csv.DictReader(io.StringIO(raw.decode()))
    if reader.fieldnames != FIELDS:
        raise ValueError('Incorrect title columns')
    rows = list(reader)
    expected = list(expected_events(policy))
    if len(rows) != len(expected):
        raise ValueError('Incomplete title checkpoints')
    prev = -1
    for check,(row,want) in enumerate(zip(rows,expected),1):
        if set(row) != set(FIELDS) or any(v is None for v in row.values()):
            raise ValueError('Malformed title checkpoint')
        page,pc,event,phase,brightness,polls,flag,inp = want
        values = (int(row['page']),row['pc'],row['event'],int(row['phase']),int(row['brightness']),int(row['polls']),int(row['skip_flag']))
        step = int(row['step'])
        if (values != want[:-1] or int(row['week']) != week or int(row['policy']) != policy or
            int(row['checks']) != check or not prev <= step < 1500 or not 0 <= int(row['wram_raw']) <= 0x20000 or
            not re.fullmatch(r'0[0-9a-f]{3}',row['input']) or (inp is not None and int(row['input'],16)!=inp)):
            raise ValueError(f'Incorrect title checkpoint {week}/{policy}/{check}: {values} expected {want}')
        prev = step
    pages = int(rows[-1]['page'])
    polls = [sum(r['event']=='poll-before' and int(r['page'])==p for r in rows) for p in (1,2)]
    done = [x for x in stderr.decode().splitlines() if x.startswith('DONE,')]
    if done != [f'DONE,{week},{policy},{prev},{pages},{polls[0]},{polls[1]},{len(rows)}']:
        raise ValueError('Missing or incorrect title completion marker')
    return dict(pages=pages,checkpoints=len(rows),polls=sum(polls),raw_wram_min=min(int(r['wram_raw']) for r in rows),raw_wram_max=max(int(r['wram_raw']) for r in rows))


def execute(exe,tmp,assets,corpus,hashes,report,capture,save_report,out):
    results = report['restored_title_results'] = []
    for week in range(1,5):
        key = f'restored_w{week}'
        with zipfile.ZipFile(corpus/f'ast{week}.zip') as z:
            members = [n for n in z.namelist() if n.endswith('.smc')]
            if len(members)!=1: raise ValueError('Ambiguous restored ROM member')
            data=z.read(members[0]); data=data[len(data)%32768:]
        if hashlib.sha256(data).hexdigest()!=hashes[key]: raise ValueError('Restored ROM hash mismatch')
        report['validated_rom_sha256'][key]=hashes[key];save_report()
        rom=tmp/f'{key}.sfc';rom.write_bytes(data)
        for policy in range(1,17):
            label=f'restored-title-w{week}-p{policy}'
            r=capture(label,[str(exe),str(rom),str(assets),str(policy)],capture_output=True,timeout=120)
            counts=validate(r.stdout,r.stderr,week,policy)
            results.append(dict(week=week,policy=policy,**counts));save_report()
        print(f'restored title week {week}: 16 policies PASS',flush=True)
    return dict(episodes=4,fixtures=len(results),pages=sum(r['pages'] for r in results),checkpoints=sum(r['checkpoints'] for r in results),polls=sum(r['polls'] for r in results),reference_only_audio_boundaries=2*len(results),matched_gameplay_frames=0)
