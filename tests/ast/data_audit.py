"""Run retained ROM-data audits without building the native engine."""
import csv
import hashlib
import json
import sys
import zipfile
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class Output:
    name: str
    rows: int
    sha256: str


@dataclass(frozen=True)
class Audit:
    name: str
    mode: str  # stdout, file, directory
    outputs: tuple[Output, ...]


# SHA-256 of canonical JSON arrays of CSV fields (including header), from
# the validated AST83 recovery manifest's retained provenance tables.
# Only aggregate controls; no ROM bytes or per-record data in this registry.
AUDITS = (
    Audit('glyph_graphics', 'file', (Output('glyph-graphics-provenance.csv', 8, 'fbf155066c708addc6826248aa0763fb91f0474e414a5b83091f37e10139cf79'),)),
    Audit('intro_damage_init', 'stdout', (Output('intro-damage-init-provenance.csv', 8, 'bd4597615640cfbe7515992cdb5b5d84cfc10888ac057e9ec4e38fe9f16f618f'),)),
    Audit('item_graphics', 'file', (Output('item-graphics-provenance.csv', 56, '5dfadae32fcc774fb430531f64ab9ac0e7300fd46f0fb3a3065325008b234832'),)),
    Audit('module_identity', 'directory', (
        Output('module-identity-provenance.csv', 96, '18b43f66c61b41d43078402af6ca7a8f77b86da3dadeabd7f18ed5ccf4fbea14'),
        Output('world-route-provenance.csv', 4, 'bb86ec6d198cb2ab480e7102f1faa724a1bd9e1b07773ffc09b0bf3f16f7b3be'),)),
    Audit('original_entrance', 'directory', (Output('original-entrance-provenance.csv', 60, '41f0e85e99fe6db8507f8b61c4e9ee8567bd09cff95dd3d39b0d5bc646d51a83'),)),
    Audit('original_finalize', 'file', (Output('original-finalization-provenance.csv', 8, '5590f838dfe80ef81bcdb4505445bacaae724978f31074538a6e9443a82bdd3e'),)),
    Audit('original_hud', 'directory', (Output('original-hud-provenance.csv', 100, '088bcac08550f5e8041aa63500d715dce61f4e33320e64d0d74c950e5684620f'),)),
    Audit('original_room_objects', 'directory', (Output('original-room-object-provenance.csv', 576, '634472e30dd0edc9f901c984d158c5cac4f56bf117ef245f7e74b99d4aede631'),)),
    Audit('text_index', 'file', (Output('text-index-provenance.csv', 8, '8b695edd4fdea76a3d9d1f2edd7a97047df5e37276e6b60639a93e6425007543'),)),
    Audit('tilemap_clear', 'stdout', (Output('tilemap-clear-provenance.csv', 8, '6829d9e69663d3edda7119cfb7d1c626938dd7c0898bbd6343647ac20ec46551'),)),
    Audit('world_load', 'directory', (
        Output('original-module-routing.csv', 24, '46262116b89aee205d5b2a6ca1110307d01b88997ebdc6385dde9b1b8b1e9803'),
        Output('original-world-load-provenance.csv', 44, '60a529cdde5f37fede3178da297ba1cd8fd2e48eb2e7057bb76a24da214adfd1'),)),
)
BY_NAME = {a.name: a for a in AUDITS}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def member(archive, predicate, label, expected, *, strip_header=False):
    """Require an unambiguous member and validate before giving it to an audit."""
    matches = [i for i in archive.infolist() if not i.is_dir() and predicate(i.filename)]
    if len(matches) != 1:
        raise ValueError(f'{label}: expected exactly one archive member, got {len(matches)}')
    info = matches[0]
    raw = archive.read(info)
    content = raw[len(raw) % 32768:] if strip_header else raw
    actual = digest(content)
    if actual != expected:
        raise ValueError(f'{label}: ROM SHA-256 mismatch')
    return info.filename, raw, actual


def snapshot_corpus(corpus, target, hashes, validated):
    """Private, temporary ZIPs: the unchanged scripts see only validated members."""
    target.mkdir()
    with zipfile.ZipFile(corpus / 'AST-PC-Corpus.zip') as src, zipfile.ZipFile(target / 'AST-PC-Corpus.zip', 'w', zipfile.ZIP_DEFLATED) as dst:
        name, raw, sha = member(src, lambda n: '(U)' in n and n.endswith('.smc'), 'us', hashes['us'])
        dst.writestr(name, raw)
        validated['us'] = sha
        for week in range(1, 5):
            key = f'original_w{week}'
            # Some historical scripts select only the Dai-N- prefix. Check
            # that wider selection, not just the narrower .bs selector.
            name, raw, sha = member(src, lambda n: f'Dai-{week}-' in n, key, hashes[key])
            if not name.endswith('.bs') or f'Dai-{week}-wa' not in name:
                raise ValueError(f'{key}: unexpected archive member name')
            dst.writestr(name, raw)
            validated[key] = sha
    for week in range(1, 5):
        key = f'restored_w{week}'
        archive = f'ast{week}.zip'
        with zipfile.ZipFile(corpus / archive) as src, zipfile.ZipFile(target / archive, 'w', zipfile.ZIP_DEFLATED) as dst:
            name, raw, sha = member(src, lambda n: n.endswith('.smc'), key, hashes[key], strip_header=True)
            dst.writestr(name, raw)
            validated[key] = sha


def csv_fingerprint(path):
    with path.open(encoding='utf-8', newline='') as f:
        rows = list(csv.reader(f, strict=True))
    if not rows or not rows[0] or any(not h for h in rows[0]) or len(set(rows[0])) != len(rows[0]):
        raise ValueError(f'{path.name}: invalid CSV header')
    if any(len(row) != len(rows[0]) for row in rows[1:]):
        raise ValueError(f'{path.name}: inconsistent CSV width')
    return len(rows) - 1, digest(json.dumps(rows, separators=(',', ':'), ensure_ascii=False).encode('utf-8'))


def validate_output(path, contract):
    count, sha = csv_fingerprint(path)
    if count != contract.rows:
        raise ValueError(f'{contract.name}: expected {contract.rows} rows, got {count}')
    if sha != contract.sha256:
        raise ValueError(f'{contract.name}: canonical CSV differs from AST83 control')
    return dict(file=contract.name, rows=count, canonical_sha256=sha, control_sha256=contract.sha256)


def execute(here, corpus, out, tmp, hashes, selected, report, capture, save_report):
    report['scope'] = 'pinned ROM source data and historical provenance only; no native engine execution'
    report['validated_rom_sha256'] = {}
    report['audit_controls'] = 'AST83 canonical CSV SHA-256 (header and ordered rows)'
    report['audit_results'] = []
    report['selected_audits'] = [a.name for a in selected]
    save_report()
    inputs = tmp / 'audit-corpus'
    snapshot_corpus(corpus, inputs, hashes, report['validated_rom_sha256'])
    save_report()
    for audit in selected:
        directory = out / audit.name
        directory.mkdir()
        cmd = [sys.executable, '-I', str(here / f'audit_{audit.name}.py'), str(inputs)]
        if audit.mode == 'directory':
            cmd.append(str(directory))
        elif audit.mode == 'file':
            cmd.append(str(directory / audit.outputs[0].name))
        case = dict(audit=audit.name, status='RUNNING', outputs=[])
        report['audit_results'].append(case)
        save_report()
        try:
            # Isolated Python ignores PYTHONOPTIMIZE and keeps the original
            # scripts' assertions enabled, regardless of caller environment.
            result = capture('audit-' + audit.name, cmd, capture_output=True, timeout=90, cwd=tmp)
            if audit.mode == 'stdout':
                (directory / audit.outputs[0].name).write_bytes(result.stdout)
            expected = {o.name for o in audit.outputs}
            if {p.name for p in directory.iterdir()} != expected:
                raise ValueError(f'{audit.name}: unexpected/missing output files')
            for contract in audit.outputs:
                case['outputs'].append(validate_output(directory / contract.name, contract))
            case['status'] = 'PASS'
        except Exception:
            case['status'] = 'FAIL'
            save_report()
            raise
        save_report()
        print('audit PASS', audit.name, sum(o.rows for o in audit.outputs), flush=True)
    return dict(audits=len(selected), audit_tables=sum(len(a.outputs) for a in selected), audit_rows=sum(o.rows for a in selected for o in a.outputs))
