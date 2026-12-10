#!/usr/bin/env python3
"""Replay the native cold sword route through SDL events; not a ROM differential."""
import argparse
import concurrent.futures as cf
import hashlib
import itertools
import json
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('build', type=Path, help='directory with zelda3 and orig1.rom/supp1.rom')
    p.add_argument('headless', type=Path, help='compiled original_episode_progression_probe')
    p.add_argument('observer', type=Path, help='compiled desktop_cold_replay_probe.so')
    p.add_argument('results', type=Path)
    p.add_argument('--audio', action='store_true', help='paced audio-enabled replay for identity 1, both avatars')
    p.add_argument('--jobs', type=int, default=4)
    args = p.parse_args()
    assert __debug__ and args.jobs > 0
    build, headless, observer, results = (x.resolve() for x in (args.build,args.headless,args.observer,args.results))
    results.mkdir(parents=True,exist_ok=True)
    assert not any(results.iterdir()), 'Use a fresh private results directory'
    config = '[Graphics]\nOutputMethod=SDL-Software\nWindowScale=1\nNewRenderer=1\n[General]\n'
    config += f'DisableFrameDelay={int(not args.audio)}\n[Sound]\nEnableAudio={int(args.audio)}\nAudioFreq=32000\nAudioChannels=2\nAudioSamples=512\n'

    def run(profile):
        i,a = profile
        common = ['--campaign','ast','--opening-preview','--episode','1','--rom',str(build/'orig1.rom'),
                  '--supplement',str(build/'supp1.rom'),'--identity',str(i),'--avatar',str(a),'--modem','offline','--fresh']
        with tempfile.TemporaryDirectory() as t:
            root = Path(t)
            (root/'zelda3.ini').write_text(config)
            host = subprocess.run([str(headless),*common,'--save-out',str(root/'host.sram')],cwd=root,
                                  env=dict(os.environ,AST_PROGRESSION_ROUTE='sword',AST_SWORD_TRACE='1'),
                                  text=True,capture_output=True,timeout=180)
            prefix=f'i{i}-a{a}'
            (results/f'{prefix}-headless.stdout').write_text(host.stdout)
            (results/f'{prefix}-headless.stderr').write_text(host.stderr)
            host.check_returncode()
            trace=[l for l in host.stdout.splitlines() if l.startswith('T ')]
            end=next(l for l in host.stdout.splitlines() if l.startswith('NATURAL_SWORD '))
            assert trace and [int(l.split()[1]) for l in trace]==list(range(len(trace)))
            assert int(end.split('end=')[1].split()[0])==len(trace)-1
            (root/'trace.txt').write_text('\n'.join(trace+[end])+'\n')
            expected=(root/'host.sram').read_bytes()
            assert len(expected)==0x4000
            rows=[]
            for mode in ('keyboard','controller'):
                env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy',AST_TRACE=str(root/'trace.txt'),LD_PRELOAD=str(observer))
                env.pop('CONTROLLER',None)
                if mode=='controller':env['CONTROLLER']='1'
                proc=subprocess.run([str(build/'zelda3'),*common,'--save-out',str(root/f'{mode}.sram')],cwd=root,env=env,text=True,capture_output=True,timeout=180)
                (results/f'{prefix}-{mode}.stdout').write_text(proc.stdout)
                (results/f'{prefix}-{mode}.stderr').write_text(proc.stderr)
                proc.check_returncode()
                assert (root/f'{mode}.sram').read_bytes()==expected,(i,a,mode,'save mismatch')
                row=dict(s.split('=') for s in next(l for l in proc.stdout.splitlines() if l.startswith('COLD_SDL PASS ')).split()[2:])
                assert int(row['logical'])==len(trace)-1 and int(row['presents'])==len(trace)-1+8
                assert row['mode']==mode and row['sword']=='1' and row['room']=='0044'
                assert end in proc.stdout.splitlines()
                if args.audio:
                    audio=dict(s.split('=') for s in next(l for l in proc.stdout.splitlines() if l.startswith('COLD_AUDIO ')).split()[1:])
                    assert int(audio['callbacks'])>int(audio['entry_callbacks'])>100 and int(audio['nonzero'])>1000
                else:
                    assert 'COLD_AUDIO ' not in proc.stdout
                    audio={}
                rows.append(dict(identity=i,avatar=a,checkpoints=len(trace),save_sha256=hashlib.sha256(expected).hexdigest(),**row,audio=audio))
            assert {k:v for k,v in rows[0].items() if k not in ('mode','audio')}=={k:v for k,v in rows[1].items() if k not in ('mode','audio')}
            print(f'PASS identity={i} avatar={a} frames={len(trace)-1} two modes, SRAM and sampled render exact',flush=True)
            return rows

    with cf.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        allrows=[r for pair in pool.map(run,itertools.product([1] if args.audio else range(1,8),range(2))) for r in pair]
    (results/'summary.json').write_text(json.dumps(allrows,indent=2)+'\n')
    print(f'PASS {len(allrows)} SDL runs, {sum(r["checkpoints"] for r in allrows)} state checkpoints, {sum(int(r["presents"]) for r in allrows)} presents, {sum(int(r["events"]) for r in allrows)} events',flush=True)


if __name__=='__main__':
    main()
