#!/usr/bin/env python3
"""P10 preparation acceptance. Read-only, no imported source execution, no activation."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import subprocess
from check_review import load,require
from review_progress import candidate,git_blob,sha,counters
from execution_status import snapshot
from verify_frozen_scope import verify
from plan_workload import build
from index_dependencies import make as dependencies
from plan_acceptance import make as acceptance
from review_gateway import source_binding,source_output,MAX_WIRE,MAX_SOURCE

def git(root,*args):return subprocess.check_output(['git','-C',str(root),*args])
def current_files(root,files):
    for p,raw in files.items():require((root/p).read_bytes()==raw,'regeneration mismatch '+p)
    return len(files)
def check_receipts(root,rs,base):
    checked=0
    def historical(commit,items):
        nonlocal checked
        for i in items:
            raw=git(root,'show',commit+':'+i['path'])
            require(len(raw)==i['bytes'] and git_blob(raw)==i['blob'],'historical receipt mismatch '+i['path'])
            checked+=1
    def immutable(items):
        nonlocal checked
        for i in items:
            raw=(root/i['path']).read_bytes()
            require(len(raw)==i['bytes'] and git_blob(raw)==i['blob'],'immutable receipt mismatch '+i['path'])
            if 'sha256' in i:require(sha(raw)==i['sha256'],'SHA256 mismatch '+i['path'])
            checked+=1
    for n,r in enumerate(rs,1):
        require(r['round']==n and r['id']==f'P{n:02d}' and r['status']=='DONE' and r['cycle']=='LGRP-PREP-10','round receipt mismatch')
        require(r.get('baseline_commit',r.get('baseline_import_commit'))==base,'round baseline mismatch')
        require(r['remaining_preparation_rounds']==10-n and r['next']==f'P{n+1:02d}','round continuity')
    for s in rs[0]['source_trees']:
        require(git(root,'rev-parse',base+':'+s['destination']).decode().strip()==s['tree_sha1'],'import tree mismatch')
    r=rs[1];historical(r['evidence']['verified_commit'],r['evidence']['artifacts'])
    r=rs[2];historical(r['evidence']['candidate_commit'],r['evidence']['artifacts']);immutable([r['candidate']['index'],r['candidate']['workload']]+r['candidate']['shards'])
    r=rs[3];historical(r['evidence']['index_commit'],r['evidence']['artifacts']);immutable(r['index_files']+r['overlay_files'])
    r=rs[4];historical(r['evidence']['assignment_commit'],r['evidence']['artifacts']);immutable(r['generated_files'])
    r=rs[5];historical(r['evidence']['status']['verified_commit'],r['evidence']['tools']);immutable(r['generated_files'])
    r=rs[6];historical(r['evidence']['final_run']['verified_commit'],r['evidence']['tools'])
    r=rs[7];historical(r['evidence']['bridge']['verified_commit'],r['evidence']['tools'])
    r=rs[8];historical(r['evidence']['final']['commit'],r['evidence']['tools']);immutable(r['evidence']['tools'])
    return checked
def check_ci(root):
    ws=sorted((root/'.github/workflows').glob('*.yml'))
    auto=[]
    for path in ws:
        w=path.read_text()
        require('contents: read' in w and 'contents: write' not in w and 'runs-on: ubuntu-24.04' in w,'workflow permission/runner '+path.name)
        require(not re.search(r'^\s*schedule:',w,re.M),'scheduled workflow')
        require(not re.search(r'^\s*uses:',w,re.M),'external action')
        if re.search(r'^\s*push:',w,re.M):auto.append(path.name)
        else:require(re.search(r'^\s*workflow_dispatch:',w,re.M),'unknown trigger')
    require(set(auto)=={'review-bridge.yml','verify-p10.yml'},'unexpected automatic workflow')
    bridge=(root/'.github/workflows/review-bridge.yml').read_text()
    require("paths: ['review/automation/REQUEST.json']" in bridge and 'timeout-minutes: 5' in bridge and 'python3 tools/test_review_bridge.py' not in bridge,'bridge policy')
    return dict(workflows=len(ws),automatic=auto,manual=len(ws)-len(auto))
def audit(root):
    require(not git(root,'status','--porcelain'),'dirty checkout')
    prep=load(root,'review/preparation/STATE.json');ex=load(root,'review/execution/STATE.json')
    require(prep['completed_rounds']==9 and prep['next_round']=='P10' and prep['execution_paused'] and ex['execution_paused'],'not P10 paused')
    require(not (root/'review/execution/FREEZE.json').exists(),'unexpected freeze')
    require([r['status'] for r in prep['rounds']]==['DONE']*9+['PLANNED'],'preparation prefix')
    rs=[load(root,f'review/preparation/rounds/P{n:02d}.json') for n in range(1,10)]
    receipts=check_receipts(root,rs,prep['baseline_commit'])
    scope=verify(root)
    require(scope['branch_entries']==1086 and scope['unique_blobs']==669 and scope['unique_lines']==78932 and scope['unique_bytes']==7559471,'frozen scope totals')
    work,_,_=build(root);nav,_=dependencies(root);acc,_=acceptance(root);exe,sch,rows=candidate(root)
    files=dict(source_plan=current_files(root,work),navigation=current_files(root,nav),acceptance=current_files(root,acc),execution=current_files(root,exe))
    require(sch['ordered_sha256']==ex['schedule_sha256']==prep['candidate_plan']['execution']['ordered_sha256'],'schedule identity')
    require(sch['total_units']==1761 and sch['counts']==dict(READ=1356,CROSS=107,ROLLUP=288,GATE=9,RECONCILE=1),'exact count')
    require(len(sch['topic_roots'])==22 and len(sch['legacy'])==13,'topic/legacy coverage')
    require(all(x['ordinal']==i for i,x in enumerate(rows,1)) and len({x['id'] for x in rows})==len(rows),'ordinal identity')
    require(counters(sch,rows,len(rows))['completed_blobs']==669,'terminal blob total')
    report,actual,_=snapshot(root)
    require(report['execution_status']=='PAUSED' and report['attempts']['total']==0 and report['verified']['progress']==counters(sch,rows,0) and ex['revision']==0,'zero state')
    require(rows==actual,'snapshot differs')
    binding=source_binding(root)
    sizes=[len(source_output(root,u,binding)) for u in rows if u['kind']=='READ']
    require(len(sizes)==1356 and max(sizes)<=MAX_WIRE,'source transport')
    delta=load(root,'review/delta/STATE.json')
    require(delta['baseline_commit']==prep['baseline_commit'] and not delta['changes_included_in_active_baseline'],'delta mixing')
    ci=check_ci(root)
    return dict(status='PASS',head=git(root,'rev-parse','HEAD').decode().strip(),preparation_receipts=9,receipt_hash_checks=receipts,regenerated_files=files,source_trees=3,source_paths=1086,scope=sch['scope'],schedule_sha256=sch['ordered_sha256'],units=len(rows),counts=sch['counts'],topics=len(sch['topic_roots']),legacy_findings=len(sch['legacy']),source_outputs=len(sizes),maximum_wire_bytes=max(sizes),ci=ci,actual_done=0,actual_attempts=0,actual_events=0,actual_paused=True,first_unit=rows[0]['id'],last_unit=rows[-1]['id'],source_executed=False,semantic_certified=False)
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('workspace',type=Path);a=p.parse_args();print(json.dumps(audit(a.workspace.resolve()),indent=2))
