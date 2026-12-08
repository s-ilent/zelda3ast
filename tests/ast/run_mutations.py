#!/usr/bin/env python3
"""Diagnostic mutation test of the private runner, never a merge gate.
Only exact source anchors are replaced in disposable, isolated checkouts.
An infrastructure failure is not a detected mutation.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


@dataclass(frozen=True)
class Mutation:
    name: str
    path: str
    anchor: str
    replacement: str
    suite: str
    case: str
    region: str
    offset: str
    expected: str = 'DETECTED'


MUTATIONS = (
    Mutation('exit-indoor-flag','src/overworld.c',
             'void LoadOverworldFromDungeon() {  // 82e4a3\n  player_is_indoors = 0;',
             'void LoadOverworldFromDungeon() {  // 82e4a3\n  player_is_indoors = 1;',
             'full','overworld-exit-w0','WRAM','0001b'),
    Mutation('outdoor-bgmode','src/overworld.c',
             '  BGMODE_copy=9;\n  dung_want_lights_out=',
             '  BGMODE_copy=8;\n  dung_want_lights_out=',
             'full','overworld-properties-w1','WRAM','00094'),
    Mutation('hud-floor-timer','src/hud.c',
             '  WORD(hud_floor_changed_timer) = hud_floor_changed_timer == 0xbf ? 0 : hud_floor_changed_timer + 1;',
             '  WORD(hud_floor_changed_timer) = hud_floor_changed_timer == 0xbf ? 0 : hud_floor_changed_timer + 2;',
             'C','original_live_hud_probe-w1','WRAM','004a0'),
    # Explicit known blind spot: this byte is in the pre-existing HUD scratch
    # exclusion. Do not treat survival as proof that the write is harmless.
    Mutation('hud-excluded-scratch','src/hud.c',
             'static void Hud_OriginalAstFloorIndicator(void) {\n',
             'static void Hud_OriginalAstFloorIndicator(void) {\n  g_ram[0] ^= 1;\n',
             'C','original_live_hud_probe-w1','WRAM','00000','SURVIVED'),
)


def classify(report, returncode, mutation):
    if returncode == 0 and report.get('status') == 'PASS':
        return 'SURVIVED'
    if returncode == 0 or report.get('status') != 'FAIL':
        return 'ERROR'
    for case in report.get('cases', []):
        if case.get('test') != mutation.case or case.get('status') != 'FAILED':
            continue
        evidence = case.get('diagnostics',{}).get('first_reported_difference_by_region',{}).get(mutation.region,{})
        if evidence.get('offset') == mutation.offset:
            return 'DETECTED'
    return 'ERROR'


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('corpus',type=Path);p.add_argument('results',type=Path)
    p.add_argument('--jobs',type=int,default=2);p.add_argument('--workers',type=int,default=2)
    args=p.parse_args()
    if min(args.jobs,args.workers)<1:p.error('positive jobs/workers required')
    root=Path(__file__).resolve().parents[2]
    corpus=args.corpus.resolve();out=args.results.resolve()
    if out.is_relative_to(root):p.error('private results must be outside checkout')
    out.mkdir(parents=True,exist_ok=True)
    if any(out.iterdir()):p.error('fresh results directory required')
    names=subprocess.check_output(['git','ls-files','-z'],cwd=root).decode().split('\0')
    files=[n for n in names if n.startswith(('src/','snes/','third_party/','assets/','other/','tests/ast/')) and (root/n).is_file()]
    def launch(label,suite,mutation=None):
        with tempfile.TemporaryDirectory(prefix='ast-mutation-') as d:
            checkout=Path(d)/'checkout';checkout.mkdir()
            for n in files:
                target=checkout/n;target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(root/n,target)
            subprocess.run(['git','init','-q'],cwd=checkout,check=True)
            subprocess.run(['git','add','.'],cwd=checkout,check=True)
            subprocess.run(['git','-c','user.name=Verification','-c','user.email=verification@example.invalid','commit','-qm','Local mutation fixture'],cwd=checkout,check=True)
            if mutation:
                f=checkout/mutation.path
                s=f.read_bytes();anchor=mutation.anchor.encode();replacement=mutation.replacement.encode()
                if b'\r\n' in s:anchor=anchor.replace(b'\n',b'\r\n');replacement=replacement.replace(b'\n',b'\r\n')
                if s.count(anchor)!=1:raise ValueError(f'{mutation.name}: anchor not unique')
                mutated=s.replace(anchor,replacement,1);f.write_bytes(mutated)
                provenance=dict(path=mutation.path,original_sha256=hashlib.sha256(s).hexdigest(),mutated_sha256=hashlib.sha256(mutated).hexdigest())
            else:provenance={}
            with (out/(label+'.log')).open('wb') as log:
                r=subprocess.run([sys.executable,str(checkout/'tests/ast/run_overworld_compare.py'),str(corpus),str(out/label),'--suite',suite,'--jobs',str(args.jobs)],cwd=checkout,stdout=log,stderr=subprocess.STDOUT)
            rp=out/label/'verification-report.json'
            report=json.loads(rp.read_text()) if rp.is_file() else {}
            status=classify(report,r.returncode,mutation) if mutation else ('PASS' if r.returncode==0 and report.get('status')=='PASS' else 'ERROR')
            result=dict(name=label,suite=suite,status=status,returncode=r.returncode,**provenance)
            if mutation:result.update(expected=mutation.expected,matched=status==mutation.expected)
            print(label,status,flush=True)
            return result
    with ThreadPoolExecutor(max_workers=args.workers) as pool:
        baselines=list(pool.map(lambda suite:launch('baseline-'+suite,suite),('full','C')))
        if not all(b['status']=='PASS' for b in baselines):
            (out/'mutation-summary.json').write_text(json.dumps(dict(status='ERROR',baselines=baselines,mutations=[]),indent=2)+'\n');return 1
        results=list(pool.map(lambda m:launch(m.name,m.suite,m),MUTATIONS))
    ok=all(r['matched'] for r in results)
    (out/'mutation-summary.json').write_text(json.dumps(dict(status='PASS' if ok else 'FAIL',baselines=baselines,mutations=results),indent=2)+'\n')
    return 0 if ok else 1


if __name__=='__main__':sys.exit(main())
