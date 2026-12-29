#!/usr/bin/env python3
"""Read a verified frozen plan slice from a ZIP, checkout or Git object database."""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import subprocess
import sys
import zipfile


def read_blob(source, path, commit, blob):
    safe = PurePosixPath(path)
    if safe.is_absolute() or '..' in safe.parts:
        raise ValueError('unsafe path')
    if source.is_dir():
        if (source / '.git').exists():
            observed = subprocess.check_output(['git', '-C', str(source), 'rev-parse', f'{commit}:{path}'], text=True).strip()
            if observed != blob:
                raise ValueError('Git commit/path/blob mismatch')
            return subprocess.check_output(['git', '-C', str(source), 'cat-file', 'blob', blob])
        candidate = source.joinpath(*safe.parts).resolve()
        if not candidate.is_relative_to(source.resolve()):
            raise ValueError('path escapes checkout')
        return candidate.read_bytes()
    with zipfile.ZipFile(source) as z:
        if z.comment.decode('ascii') != commit:
            raise ValueError('ZIP commit comment mismatch')
        matches = [n for n in z.namelist() if not n.endswith('/') and n.partition('/')[2] == path]
        if len(matches) != 1:
            raise ValueError('expected exactly one matching archive entry')
        return z.read(matches[0])


def read_slice(data, s):
    sha = hashlib.sha1(b'blob ' + str(len(data)).encode('ascii') + b'\0' + data).hexdigest()
    if sha != s['blob'] or len(data) != s['blob_bytes']:
        raise ValueError('Git blob hash/size mismatch')
    data.decode('utf-8')
    start, end = s['start'], s['end']
    if not 0 <= start < end <= len(data):
        raise ValueError('bad interval')
    if start and data[start-1:start] != b'\n' or end != len(data) and data[end-1:end] != b'\n':
        raise ValueError('slice not aligned to complete LF lines')
    chunk = data[start:end]
    first = data[:start].count(b'\n') + 1
    count = chunk.count(b'\n') + int(not chunk.endswith(b'\n'))
    last = first + count - 1
    if (first, last, count) != (s['first_line'], s['last_line'], s['line_count']):
        raise ValueError('planned line bounds mismatch')
    return first, last, chunk.decode('utf-8')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--workspace', type=Path, required=True)
    ap.add_argument('--shard', required=True)
    ap.add_argument('--package', required=True)
    ap.add_argument('--slice', type=int, required=True, help='1-based ordinal')
    ap.add_argument('--source', type=Path, required=True, help='ZIP, plain frozen checkout, or Git worktree')
    args = ap.parse_args()
    state = json.loads((args.workspace/'review/STATE.json').read_text(encoding='utf-8'))
    plan = json.loads((args.workspace/state['plan_index']).read_text(encoding='utf-8'))
    if args.shard not in {s['path'] for p in plan['phases'] for s in p['shards']}:
        raise ValueError('shard is not part of active plan')
    idx = json.loads((args.workspace/plan['source_index']).read_text(encoding='utf-8'))
    packages = json.loads((args.workspace/args.shard).read_text(encoding='utf-8'))
    p = next(p for p in packages if p['id'] == args.package)
    if not 1 <= args.slice <= len(p['slices']):
        raise ValueError('slice ordinal out of range')
    s = p['slices'][args.slice-1]
    commit = next(r['commit'] for r in idx['refs'] if r['key'] == s['ref'])
    first, last, chunk = read_slice(read_blob(args.source,s['path'],commit,s['blob']),s)
    print(json.dumps({'package':p['id'],'slice':args.slice,'path':s['path'],'commit':commit,'blob':s['blob'],'verified':True,'start':s['start'],'end':s['end'],'first_line':first,'last_line':last,'line_count':last-first+1},ensure_ascii=False))
    lines=chunk.split('\n')
    if lines[-1]=='': lines.pop()
    for number,line in enumerate(lines,first):
        sys.stdout.write(f'{number}: {line}\n')


if __name__ == '__main__':
    main()
