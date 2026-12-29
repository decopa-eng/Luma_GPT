#!/usr/bin/env python3
"""Read-only runner bridge for connector-only agents. No remote mutation."""
import base64
import json
from pathlib import Path
from check_review import require
from review_gateway import run,MAX_WIRE
from review_publish import git,prepare
from review_transaction import transaction,hexsha
from review_progress import sha
from plan_workload import encoded
REQUEST='review/automation/REQUEST.json'
MAX_REQUEST=131072
MAX_PROPOSAL=65536
CHUNK=1200
def frames(raw,cap):
    require(0<len(raw)<=cap,'transport payload exceeds cap; no truncation')
    b64=base64.b64encode(raw).decode('ascii')
    chunks=[b64[i:i+CHUNK] for i in range(0,len(b64),CHUNK)]
    return [f'LGRP_TRANSPORT_V1 bytes={len(raw)} sha256={sha(raw)} chunks={len(chunks)}']+[f'LGRP_CHUNK {i}/{len(chunks)} {x}' for i,x in enumerate(chunks,1)]
def bound_request(root,head):
    require(hexsha(head) and git(root,'rev-parse','HEAD').decode().strip()==head,'trigger HEAD mismatch')
    require(not git(root,'status','--porcelain'),'dirty bridge checkout')
    parent=git(root,'show','-s','--format=%P',head).decode().strip()
    require(hexsha(parent),'single parent required')
    require(git(root,'diff-tree','--no-commit-id','--name-only','-r','-z',parent,head)==(REQUEST+'\0').encode(),'request commit may change only request file')
    raw=(root/REQUEST).read_bytes();require(len(raw)<=MAX_REQUEST,'request exceeds cap')
    r=json.loads(raw)
    require(r.get('schema')==1 and r.get('expected_parent')==parent,'request parent mismatch')
    return r
def execute(root,head):
    r=bound_request(root,head)
    if r.get('kind')=='query':
        require(r.get('action') in ('status','next','source','context','record','draft','obligations'),'query action not allowed')
        raw=run(root,r['action'],r.get('forecast',0),r.get('preparation_probe') is True,r.get('record_id'),r.get('part','json'),r.get('offset',0),r.get('limit',4096))
        return frames(raw,MAX_WIRE)
    require(r.get('kind')=='proposal','unknown request kind')
    req=dict(r['transaction'])
    require('expected_head' not in req,'bridge assigns exact trigger HEAD')
    req['expected_head']=head
    tx=transaction(root,head,req);receipt=prepare(root,tx)
    raw=encoded(dict(**receipt,action=tx['action'],unit_id=tx['unit_id'],expected_revision=tx['expected_revision'],tree_elements=[dict(path=p,mode='100644',type='blob',content=v.decode('utf-8')) for p,v in sorted(tx['files'].items())]))
    return frames(raw,MAX_PROPOSAL)
def main():
    import argparse
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('workspace',type=Path);p.add_argument('--head',required=True);a=p.parse_args()
    print('\n'.join(execute(a.workspace.resolve(),a.head)))
if __name__=='__main__':main()
