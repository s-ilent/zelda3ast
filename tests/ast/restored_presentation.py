"""Bounded restoration presentation, not a gameplay frame or boot gate."""
import csv
import hashlib
import io
import zipfile


def validate(raw, week, segment):
    if week not in range(1,5): raise ValueError('Invalid episode')
    if segment not in ('logo','save-fade'): raise ValueError('Invalid segment')
    save = segment == 'save-fade'
    rows = list(csv.DictReader(io.StringIO(raw.decode())))
    if len(rows) != (16 if save else 197):
        raise ValueError('Incomplete logo presentation')
    for step, row in enumerate(rows):
        if not save and step>=194:
            expected=dict(week=str(week),step=str(step),pc=('c1f125','c1f16b','c1f190')[step-194],hold_count='192',forced_blank='1',brightness='0',vram='0',cgram='0',oam='0',sram='0',audio_writes='0',audio_value='0')
            if set(row)!=set(expected)|{'wram_raw','stack_raw'} or any(row[k]!=v for k,v in expected.items()) or (row['wram_raw'],row['stack_raw']) != ('10','8'):
                raise ValueError('Incorrect title graphics checkpoint')
            continue
        expected = dict(week=str(week), step=str(step),
                        pc=('a48382' if step==0 else 'a48398' if step==15 else 'a48394') if save else ('a88117' if step == 0 else 'a88125' if step == 1 else 'a88138' if step == 193 else 'a88134'),
                        hold_count=str(step if save else max(0,step-1)), forced_blank=str(int(not save and step==0)), brightness=str(step if save else 15 if step else 0),
                        vram='0', cgram='0', oam='0', sram='0', audio_writes=str(int(save)), audio_value='11' if save else '0')
        if set(row) != set(expected) | {'wram_raw','stack_raw'} or any(row[k]!=v for k,v in expected.items()):
            raise ValueError(f'Incorrect logo checkpoint: {week}/{step}')
        if int(row['wram_raw']) < int(row['stack_raw']) or not 0 <= int(row['stack_raw']) <= 256 or (not save and (row['wram_raw'],row['stack_raw']) != ('10','8')):
            raise ValueError('Incorrect raw difference count')
    if len({(r['wram_raw'],r['stack_raw']) for r in rows[:194]}) != 1: raise ValueError('Raw differences changed during presentation')
    return rows


def execute(exe,tmp,assets,corpus,hashes,report,capture,save_report,out):
    for week in range(1,5):
        key=f'restored_w{week}'
        with zipfile.ZipFile(corpus/f'ast{week}.zip') as z:
            members=[n for n in z.namelist() if n.endswith('.smc')]
            if len(members)!=1: raise ValueError('Ambiguous restored ROM member')
            data=z.read(members[0]); data=data[len(data)%32768:]
        if hashlib.sha256(data).hexdigest()!=hashes[key]: raise ValueError('Restored ROM hash mismatch')
        report['validated_rom_sha256'][key]=hashes[key];save_report()
        rom=tmp/f'{key}.sfc';rom.write_bytes(data)
        for segment in ('logo','save-fade'):
            label=f'restored-presentation-w{week}-{segment}'
            r=capture(label,[str(exe),str(rom),str(assets),segment],capture_output=True,timeout=120)
            validate(r.stdout,week,segment)
            print(label,'PASS',flush=True)
    return dict(episodes=4,fixtures=8,checkpoints=852,title_graphics_checkpoints=12,hold_polls=768,fade_checkpoints=64,matched_gameplay_frames=0)
