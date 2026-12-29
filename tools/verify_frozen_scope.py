#!/usr/bin/env python3
"""P02: reconcile all stored indexes and planned line ranges against imported Git objects."""
import argparse
import hashlib
import json
from collections import defaultdict
from pathlib import Path
import subprocess

from check_review import load, require, verify_plan, verify_ledger
from read_review_slice import frozen_locator, read_frozen_blob, read_slice


def git(root, *args):
    return subprocess.check_output(['git', '-C', str(root), *args])


def tree_id(root, commit, path):
    return git(root, 'rev-parse', f'{commit}:{path}').decode('ascii').strip()


def tree_rows(root, tree):
    rows = []
    for raw in git(root,'ls-tree','-r','-l','-z',tree).split(b'\0'):
        if not raw:
            continue
        meta,path = raw.split(b'\t',1)
        mode,kind,blob,size = meta.decode('ascii').split()
        require(kind == 'blob' and mode == '100644', 'unexpected frozen tree entry')
        rows.append({'path':path.decode('utf-8'),'blob':blob,'bytes':int(size),'mode':mode})
    return sorted(rows,key=lambda row:row['path'])


def exact_inventory(expected, actual):
    require(len({r['path'] for r in expected}) == len(expected), 'duplicate indexed path')
    require(sorted(expected,key=lambda r:r['path']) == actual, 'exact frozen inventory mismatch')


def compare_rows(baseline, observed):
    """Path-sensitive delta; rename is represented as remove/add; identical blobs do not erase path-role changes."""
    def unique(rows):
        result = {}
        for r in rows:
            p = r['path']
            require(p and p not in result, 'duplicate or empty path in delta input')
            result[p] = r
        return result
    a,b = unique(baseline),unique(observed)
    return {
        'added':[b[p] for p in sorted(b.keys()-a.keys())],
        'removed':[a[p] for p in sorted(a.keys()-b.keys())],
        'modified':[{'before':a[p],'after':b[p]} for p in sorted(a.keys()&b.keys()) if a[p] != b[p]],
    }


def verify(root):
    state=load(root,'review/STATE.json')
    plan=load(root,state['plan_index'])
    index=load(root,plan['source_index'])
    manifest=load(root,index['baseline']['manifest'])
    require(state['execution_paused'] is True and state['completed_packages']==0,'P02 expects paused zero-credit review')
    require(state['baseline_id']==manifest['baseline_id'] and state['baseline_commit']==manifest['import']['commit'],'state baseline mismatch')
    require(index['baseline']['repository']=='decopa-eng/Luma_GPT','wrong baseline repository')
    inventories={r['key']:[e for path in r['inventory'] for e in load(root,path)] for r in index['refs']}
    blobs=[b for path in index['blob_shards'] for b in load(root,path)]
    packages=[p for ph in plan['phases'] for shard in ph['shards'] for p in load(root,shard['path'])]
    verify_plan(index,inventories,blobs,plan,packages)
    ledgers={p['phase']:load(root,p['ledger']) for p in plan['phases']}
    ledger=verify_ledger(index,plan,packages,ledgers,state)
    by_blob=defaultdict(list)
    for p in packages:
        for s in p['slices']:
            by_blob[s['blob']].append(s)
    refs={r['key']:r for r in index['refs']}
    require(set(refs)=={s['key'] for s in manifest['snapshots']},'snapshot set mismatch')
    counts=[]
    head=git(root,'rev-parse','HEAD').decode('ascii').strip()
    # Full exact per-path comparison, not a count or FNV-only check.
    for snap in manifest['snapshots']:
        ref=refs[snap['key']]
        commit,path=frozen_locator(index,manifest,{'ref':ref['key'],'path':'README.md'})
        prefix=path.rsplit('/',1)[0]
        require(prefix==snap['destination'],'wrong baseline prefix')
        expected=snap['tree_sha1']
        require(tree_id(root,commit,prefix)==expected,'import subtree mismatch')
        require(tree_id(root,head,prefix)==expected,'current HEAD source changed')
        actual=tree_rows(root,expected)
        exact_inventory(inventories[ref['key']],actual)
        require(len(actual)==snap['files'] and sum(x['bytes'] for x in actual)==snap['bytes'],'manifest totals mismatch')
        digest=hashlib.sha256()
        for r in actual:
            data=git(root,'cat-file','blob',r['blob'])
            require(len(data)==r['bytes'],'size mismatch')
            require(hashlib.sha1(b'blob '+str(len(data)).encode('ascii')+b'\0'+data).hexdigest()==r['blob'],'blob hash mismatch')
            data.decode('utf-8')
            digest.update(f"{r['path']}\t{r['mode']}\t{r['blob']}\t{r['bytes']}\t{hashlib.sha256(data).hexdigest()}\n".encode('utf-8'))
        require(digest.hexdigest()==snap['content_manifest_sha256'],'content manifest mismatch')
        counts.append({'key':ref['key'],'tree':expected,'paths':len(actual),'bytes':snap['bytes'],'manifest_sha256':digest.hexdigest()})
    lines=0; checked_slices=0; multi_path=0
    for b in blobs:
        slices=sorted(by_blob[b['blob']],key=lambda s:s['start'])
        require(bool(slices),'missing plan slices')
        data=read_frozen_blob(root,index,manifest,slices[0])
        actual_lines=data.count(b'\n')+int(bool(data) and not data.endswith(b'\n'))
        offset=0; line_count=0
        for s in slices:
            # Explicit check for each locator, even if another slice uses a shared blob.
            commit,path=frozen_locator(index,manifest,s)
            require(tree_id(root,commit,path)==s['blob'],'slice locator mismatch')
            first,last,chunk=read_slice(data,s)
            require(s['start']==offset and first==line_count+1,'slice discontinuity')
            require(chunk.encode('utf-8')==data[s['start']:s['end']],'slice bytes mismatch')
            offset=s['end'];line_count=last;checked_slices+=1
        require(offset==len(data) and line_count==actual_lines,'uncovered source content')
        lines+=actual_lines
        multi_path+=len({l['path'] for l in b['locations']})>1
    require(lines==index['unique_lf_lines']==plan['total_lines'],'source line total mismatch')
    require(checked_slices==plan['total_slices'],'slice total mismatch')
    require(multi_path==index['distinct_path_alias_blobs'],'different-path alias count mismatch')
    return {'status':'PASS','verified_head':head,'baseline':manifest['baseline_id'],'baseline_commit':manifest['import']['commit'],'snapshots':counts,'branch_entries':sum(r['paths'] for r in counts),'unique_blobs':len(blobs),'unique_bytes':sum(b['bytes'] for b in blobs),'unique_lines':lines,'duplicate_entries':sum(r['paths'] for r in counts)-len(blobs),'different_path_alias_blobs':multi_path,'verified_slices':checked_slices,'provisional_packages':len(packages),'completed_packages':ledger['completed_packages'],'semantic_review_certified':False,'source_executed':False}


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('workspace',type=Path)
    args=ap.parse_args()
    print(json.dumps(verify(args.workspace),indent=2))


if __name__=='__main__':
    main()
