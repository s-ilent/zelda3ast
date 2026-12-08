"""Historical AST52 reference-only emulator control; no native game execution."""
import csv
import hashlib
import zipfile
from pristine_control import export_upstream, first_trace_difference

STEPS = 600
TRACE_FIELDS = 'step,input,pc,module,submodule,nmi_boolean,frame_counter,sp,flags,a,x,y,db,dp,ram_fnv,sram_fnv,vram_fnv,cgram_fnv,oam_fnv,apu_cycles,mode,blank'.split(',')
WRAPPER = ('\n// Test-only visibility wrapper.\n'
           'bool BaselineFrame(uint16 input, int run) { '
           'g_snes->input1->currentState = input; '
           'RunEmulatedSnesFrame(g_snes, run); return true; }\n')


def records(raw):
    lines = raw.decode().splitlines()
    idx = next(i for i, line in enumerate(lines) if line.startswith('step,input,'))
    reader = csv.DictReader(lines[idx:])
    assert reader.fieldnames == TRACE_FIELDS, 'reference trace schema'
    rows = list(reader)
    assert len(rows) == STEPS, ('reference row count', len(rows), STEPS)
    assert all(None not in r and None not in r.values() for r in rows), 'malformed reference row'
    assert [int(r['step']) for r in rows] == list(range(STEPS)), 'reference step sequence'
    return rows


def compare(candidate, control, label, restored=False):
    diff = first_trace_difference(candidate, control)
    assert candidate == control, (label, 'first trace divergence', diff)
    rows = records(candidate)
    boundary = sum(r['pc'] == '808088' for r in rows)
    if restored:
        assert rows[-1]['pc'] == '808088' and boundary == 144, (label, 'reference boundary', boundary, rows[-1])
    return dict(test=label, steps=len(rows), trace_sha256=hashlib.sha256(candidate).hexdigest(),
                control_sha256=hashlib.sha256(control).hexdigest(), wait_boundary=boundary,
                other_boundary=len(rows)-boundary, final_pc=rows[-1]['pc'],
                final_module=rows[-1]['module'], final_submodule=rows[-1]['submodule'], status='PASS')


def execute(src, tmp, here, corpus, upstream, hashes, report, run, capture, save_report):
    base = tmp/'reference-upstream-source'
    report['reference_upstream'] = export_upstream(upstream, base)
    # Exact AST52 test visibility adapter; only appended to the temporary control TU.
    with (base/'src/zelda_cpu_infra.c').open('a') as f:
        f.write(WRAPPER)
    report['reference_upstream']['visibility_shim_sha256'] = hashlib.sha256(WRAPPER.encode()).hexdigest()
    for root, name in ((base, 'reference-upstream'), (src, 'reference-candidate')):
        cmd = ['cc','-O2','-ffunction-sections','-fdata-sections','-I.','-iquote','src']
        if root == base: cmd += ['-DBASELINE']
        cmd += [str(here/'reference_probe.c'),'src/zelda_cpu_infra.c']
        cmd += [str(p.relative_to(root)) for p in sorted((root/'snes').glob('*.c'))]
        run(cmd+['-Wl,--gc-sections','-lm','-o',str(tmp/name)],cwd=root)
    checks = report['reference_checks'] = []
    def trace(exe, rom, label):
        return capture(label,[str(tmp/exe),str(rom),str(STEPS)],capture_output=True,timeout=180).stdout
    us = src/'zelda3.sfc'
    control = trace('reference-upstream',us,'reference-us-upstream')
    candidate = trace('reference-candidate',us,'reference-us-candidate')
    checks.append(compare(candidate,control,'us-upstream-equal'));save_report()
    for w in range(1,5):
        key = f'restored_w{w}'
        with zipfile.ZipFile(corpus/f'ast{w}.zip') as z:
            b = z.read(next(n for n in z.namelist() if n.endswith('.smc')));b=b[len(b)%32768:]
        assert hashlib.sha256(b).hexdigest() == hashes[key], ('ROM hash',key)
        report['validated_rom_sha256'][key] = hashes[key]
        rom=tmp/f'{key}.sfc';rom.write_bytes(b)
        a=trace('reference-candidate',rom,key+'-first')
        b=trace('reference-candidate',rom,key+'-repeat')
        checks.append(compare(a,b,key+'-repeat-equal',restored=True));save_report()
    return checks
