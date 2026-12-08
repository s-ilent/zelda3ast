"""Rebuild the pinned, unmodified upstream ALTTP engine for headless comparison."""
import hashlib
import io
import subprocess
import sys
import tarfile

UPSTREAM_COMMIT = '45a149d8b4bb8098f53d1009f76e76e7d8b79bbf'
UPSTREAM_TREE = '5520644a23c33999e37675cd03104eb777979448'
SOURCE_DIRS = ('src', 'snes', 'assets', 'other', 'third_party')


def export_upstream(checkout, destination):
    """Read committed objects only, never the upstream worktree or index."""
    def git(*args):
        return subprocess.check_output(['git', '--no-replace-objects', '-C', str(checkout), *args])
    commit = git('rev-parse', UPSTREAM_COMMIT + '^{commit}').decode().strip()
    tree = git('rev-parse', UPSTREAM_COMMIT + '^{tree}').decode().strip()
    if commit != UPSTREAM_COMMIT or tree != UPSTREAM_TREE:
        raise ValueError('Unexpected pristine upstream revision/tree')
    raw = git('archive', UPSTREAM_TREE, *SOURCE_DIRS)
    destination.mkdir()
    with tarfile.open(fileobj=io.BytesIO(raw)) as archive:
        for member in archive:
            target = destination / member.name
            if not target.resolve().is_relative_to(destination.resolve()):
                raise ValueError('Unexpected upstream archive path')
            if member.isdir():
                target.mkdir(parents=True, exist_ok=True)
            elif member.isfile():
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(archive.extractfile(member).read())
            else:
                raise ValueError('Unexpected upstream archive member type')
    return dict(commit=commit, tree=tree)


def install_headless_loader(src):
    """Lift only the asset loader and array accessor from upstream SDL main.c."""
    orig = (src / 'src/main.c').read_text()
    start = orig.index('  static const char kAssetsSig[] = { kAssets_Sig };',
                       orig.index('static void LoadAssets() {'))
    end = orig.index('  if (g_config.features0', start)
    find = orig[orig.index('MemBlk FindInAssetArray(int asset, int idx) {'):]
    find = find.split('\n}', 1)[0] + '\n}\n'
    shim = ('#include "assets.h"\n#include <string.h>\n#include "util.h"\n'
            'const uint8 *g_asset_ptrs[kNumberOfAssets];\n'
            'uint32 g_asset_sizes[kNumberOfAssets];\n'
            'bool ZeldaInstallAssetPack(uint8 *data,size_t length) {\n'
            + orig[start:end] + 'return true;\n}\n' + find)
    with (src / 'src/assets.c').open('x') as f:
        f.write(shim)
    return hashlib.sha256(shim.encode()).hexdigest()


def extract_assets(src, rom):
    (src / 'zelda3.sfc').write_bytes(rom)
    subprocess.run([sys.executable, 'assets/restool.py', '--extract-from-rom'],
                   cwd=src, check=True, stdout=subprocess.DEVNULL)
    return src / 'zelda3_assets.dat'


def first_trace_difference(candidate, control):
    """Return the first differing emitted line (including non-CSV diagnostics)."""
    from itertools import zip_longest
    for number, (a, b) in enumerate(zip_longest(candidate.splitlines(keepends=True),
                                                control.splitlines(keepends=True)), 1):
        if a != b:
            return dict(line=number, candidate=repr(a), upstream=repr(b))
    return None
