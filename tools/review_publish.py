#!/usr/bin/env python3
"""Prepare and verify exact Git objects for connector CAS. Never updates a ref or network."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile
from check_review import require
from review_transaction import transaction,hexsha
from review_progress import git_blob,sha
from plan_workload import encoded
EXEC='review/execution/'
def git(root,*args,input=None,env=None):
    return subprocess.check_output(['git','-C',str(root),*args],input=input,env=env)
def verify_paths(tx):
    rev=tx['new_revision'];unit=tx['unit_id'];action=tx['action'];paths=set(tx['files'])
    require(action in ('CLAIM','TAKEOVER','CHECKPOINT','PARTIAL','BLOCKED','DONE'),'action')
    require(type(rev) is int and rev>0 and unit and '/' not in unit and '..' not in unit,'unit/revision')
    base={EXEC+'STATE.json',EXEC+f'events/{rev:06d}.json'}
    extras=paths-base
    if action=='CLAIM':require(not extras,'claim extras')
    elif action=='CHECKPOINT':require(extras=={EXEC+f'drafts/{rev:06d}.json'},'checkpoint extras')
    else:
        attempt=[p for p in extras if p.startswith(EXEC+'attempts/') and p[len(EXEC+'attempts/'):].removesuffix('.json').isdigit() and p.endswith('.json')]
        require(len(attempt)==1,'attempt path')
        extras=extras-set(attempt)
        if action=='DONE':
            ledgers=[p for p in extras if p.startswith(EXEC+'ledger/') and p[len(EXEC+'ledger/'):].removesuffix('.json').isdigit() and p.endswith('.json')]
            require(len(ledgers)==1 and extras==set(ledgers)|{EXEC+f'records/{unit}.json',EXEC+f'records/{unit}.md'},'DONE paths')
        else:require(not extras,'unexpected extras')
    require(base<=paths,'missing transaction files')
    require(all(isinstance(v,bytes) for v in tx['files'].values()),'non-byte content')
def verify_commit(root,tx,new):
    verify_paths(tx);base=tx['expected_head']
    require(hexsha(base) and hexsha(new),'commit identity')
    parent=git(root,'show','-s','--format=%P',new).decode().strip()
    require(parent==base,'not one exact parent')
    changes=git(root,'diff-tree','--no-commit-id','--name-only','-r','-z',base,new).split(b'\0')
    require({x.decode() for x in changes if x}==set(tx['files']),'unexpected Git changes')
    for path,raw in tx['files'].items():
        entry=git(root,'ls-tree',new,'--',path).decode().split('\t',1)[0].split()
        require(entry==['100644','blob',git_blob(raw)],'mode/blob mismatch '+path)
        require(git(root,'show',new+':'+path)==raw,'readback mismatch '+path)
        if path!=EXEC+'STATE.json':
            # append only; a file already present at base is forbidden
            old=git(root,'ls-tree',base,'--',path)
            require(not old,'immutable path overwrite '+path)
    return dict(expected_head=base,proposed_commit=new,tree=git(root,'show','-s','--format=%T',new).decode().strip(),files=[dict(path=p,blob=git_blob(v),sha256=sha(v),bytes=len(v)) for p,v in sorted(tx['files'].items())])
def prepare(root,tx):
    verify_paths(tx)
    require(git(root,'rev-parse','HEAD').decode().strip()==tx['expected_head'],'stale local HEAD')
    require(not git(root,'status','--porcelain'),'dirty workspace')
    with tempfile.TemporaryDirectory() as tmp:
        env=dict(os.environ,GIT_INDEX_FILE=str(Path(tmp)/'index'),GIT_AUTHOR_NAME='Luma_GPT review',GIT_AUTHOR_EMAIL='review@example.invalid',GIT_COMMITTER_NAME='Luma_GPT review',GIT_COMMITTER_EMAIL='review@example.invalid')
        def g(*args,input=None):return git(root,*args,input=input,env=env).decode().strip()
        g('read-tree',tx['expected_head'])
        for path,raw in tx['files'].items():
            h=g('hash-object','-w','--stdin',input=raw)
            g('update-index','--add','--cacheinfo','100644',h,path)
        new=g('commit-tree',g('write-tree'),'-p',tx['expected_head'],'-m','Review '+tx['action']+' '+tx['unit_id'])
    return verify_commit(root,tx,new)
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('workspace',type=Path);p.add_argument('--head',required=True);p.add_argument('--request',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--verify-commit');a=p.parse_args()
    root=a.workspace.resolve();out=a.output.resolve()
    require(not out.exists() and not out.is_relative_to(root),'new external output required')
    require(git(root,'rev-parse','HEAD').decode().strip()==a.head and not git(root,'status','--porcelain'),'exact clean base required')
    tx=transaction(root,a.head,json.loads(a.request.read_bytes()))
    receipt=verify_commit(root,tx,a.verify_commit) if a.verify_commit else prepare(root,tx)
    # API tree entries may be transmitted in bounded batches to create objects,
    # but the final published ref must change only once, with expected_sha.
    payload=dict(**receipt,action=tx['action'],unit_id=tx['unit_id'],expected_revision=tx['expected_revision'],tree_elements=[dict(path=p,mode='100644',type='blob',content=v.decode('utf-8')) for p,v in sorted(tx['files'].items())])
    out.write_bytes(encoded(payload))
    print(json.dumps(receipt,separators=(',',':')))
if __name__=='__main__':main()
