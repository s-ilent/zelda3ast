#!/usr/bin/env python3
"""Reject a merge whose computed Git tree is not the independently tested tree."""
import argparse
import json
from pathlib import Path
import re
import subprocess

from verify_gate_report import git, verify, verify_export


OID = re.compile(r'[0-9a-f]{40}\Z')


def require_oid(value, label):
    if not isinstance(value, str) or not OID.fullmatch(value):
        raise ValueError('Invalid ' + label + ' SHA')
    return value


def check_merge_tree(tested_tree, base, head, merge, metadata):
    """Check fresh, independently retrieved merge-object metadata; never merge."""
    for label, value in (('tested tree', tested_tree), ('base', base), ('head', head), ('merge', merge)):
        require_oid(value, label)
    if base == head:
        raise ValueError('Base and head must differ')
    if metadata['sha'] != merge:
        raise ValueError('Merge metadata SHA differs from current proposed merge')
    if [p['sha'] for p in metadata['parents']] != [base, head]:
        raise ValueError('Proposed merge parents differ from current base/head')
    if metadata['tree']['sha'] != tested_tree:
        raise ValueError('Proposed merge tree differs from independently tested tree')
    return tested_tree


def verify_merge(results, repo, candidate, manifest, metadata, base, head, merge):
    if manifest is not None:
        commit = verify_export(results, repo, manifest, candidate)
        tree = json.loads(manifest.read_text())['tree']
    else:
        commit = verify(results, repo, candidate or 'HEAD')
        tree = git(repo, 'rev-parse', commit + '^{tree}').decode().strip()
    return commit, check_merge_tree(tree, base, head, merge, metadata)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('results', type=Path)
    parser.add_argument('merge_metadata', type=Path, help='fresh GitHub GET /git/commits/<proposed merge SHA> JSON')
    parser.add_argument('--repo', type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument('--candidate', help='tested commit ID/ref (default HEAD for a Git checkout)')
    parser.add_argument('--export-manifest', type=Path)
    parser.add_argument('--base', required=True, help='fresh target branch tip SHA, not cached PR base metadata')
    parser.add_argument('--head', required=True, help='fresh PR head SHA')
    parser.add_argument('--merge', required=True, help='fresh PR computed merge commit SHA')
    args = parser.parse_args()
    try:
        commit, tree = verify_merge(args.results, args.repo, args.candidate, args.export_manifest,
                                    json.loads(args.merge_metadata.read_text()), args.base, args.head, args.merge)
    except (ValueError, KeyError, TypeError, OSError, subprocess.CalledProcessError) as exc:
        parser.exit(1, f'Merge evidence rejected: {exc}\n')
    print(f'Tested commit {commit}; computed merge tree {tree} matches. Recheck live refs immediately before merging and actual tree afterward.')


if __name__ == '__main__':
    main()
