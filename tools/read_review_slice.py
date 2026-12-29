#!/usr/bin/env python3
"""Read one frozen LGRP slice; no builds, test execution, or repository writes."""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import sys
import zipfile

def read_blob(source, path, commit):
    safe = PurePosixPath(path)
    if safe.is_absolute() or '..' in safe.parts:
        raise ValueError('unsafe path')
    if source.is_dir():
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
    if not 0 <= start <= end <= len(data):
        raise ValueError('bad interval')
    pieces = data.split(b'\n')
    offset = 0
    selected = []
    for i, part in enumerate(pieces):
        if i == len(pieces)-1 and not part:
            break
        line = part + (b'\n' if i < len(pieces)-1 else b'')
        if start <= offset < end:
            selected.append((i+1, line.decode('utf-8')))
        offset += len(line)
    return selected

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--workspace', type=Path, required=True)
    ap.add_argument('--shard', required=True, help='relative plan shard path')
    ap.add_argument('--package', required=True)
    ap.add_argument('--slice', type=int, required=True, help='1-based ordinal')
    ap.add_argument('--source', type=Path, required=True, help='ZIP or checkout root')
    args = ap.parse_args()
    idx = json.loads((args.workspace/'review/index/INDEX.json').read_text(encoding='utf-8'))
    packages = json.loads((args.workspace/args.shard).read_text(encoding='utf-8'))
    p = next(p for p in packages if p['id'] == args.package)
    if not 1 <= args.slice <= len(p['slices']):
        raise ValueError('slice ordinal out of range')
    s = p['slices'][args.slice-1]
    commit = next(r['commit'] for r in idx['refs'] if r['key'] == s['ref'])
    rows = read_slice(read_blob(args.source,s['path'],commit),s)
    print(json.dumps({'package':p['id'],'slice':args.slice,'path':s['path'],'commit':commit,'blob':s['blob'],'verified':True,'start':s['start'],'end':s['end'],'first_line':rows[0][0] if rows else None,'last_line':rows[-1][0] if rows else None,'line_count':len(rows)},ensure_ascii=False))
    for number,line in rows:
        sys.stdout.write(f'{number}: {line}')
        if not line.endswith('\n'):
            sys.stdout.write('\n')
if __name__ == '__main__':
    main()
