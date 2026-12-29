#!/usr/bin/env python3
"""Read only, exact status from candidate schedule and persisted ledger.
P07 adds claim/attempt transaction protocol. No product/source execution."""
import argparse
from collections import Counter
import json
from pathlib import Path
from check_review import load,require
from review_progress import git_blob,shards,digest,verify_records,forecast

EXEC='review/execution'
def enumerate_rows(root,folder):
    path=root/EXEC/folder
    if not path.exists():return []
    files=sorted(path.glob('*.json'))
    require([p.name for p in files]==[f'{i:06d}.json' for i in range(1,len(files)+1)],'missing or extra ordinal record '+folder)
    return [json.loads(p.read_bytes()) for p in files]

def check_attempts(rows,entries,attempts):
    done=0;counts=Counter()
    for i,a in enumerate(attempts,1):
        require(a.get('attempt_no')==i and done<len(rows) and a.get('unit_id')==rows[done]['id'],'attempt sequence mismatch')
        outcome=a.get('outcome');require(outcome in ('DONE','PARTIAL','BLOCKED'),'invalid attempt outcome')
        counts[outcome]+=1
        if outcome=='DONE':
            require(done<len(entries) and a.get('record_sha256')==entries[done]['record_sha256'],'attempt/ledger mismatch')
            done+=1
        else:require(isinstance(a.get('reason'),str) and bool(a['reason'].strip()) and not a.get('record_sha256'),'partial/blocked attempt has no reason or false DONE credit')
    require(done==len(entries),'ledger DONE missing attempt')
    return dict(total=len(attempts),DONE=counts['DONE'],PARTIAL=counts['PARTIAL'],BLOCKED=counts['BLOCKED'])

def validate_state(state,schedule,rows,result,attempts):
    require(state['plan_version']==schedule['version'] and state['schedule_sha256']==schedule['ordered_sha256'],'state schedule mismatch')
    require((state['baseline_id'],state['baseline_commit'])==(schedule['baseline_id'],schedule['baseline_commit']),'state baseline mismatch')
    require(state['progress']==result['progress'] and state['prefix_chain']==result['prefix_chain'],'state inflated or stale')
    require(state['attempts']==attempts,'state attempt counters mismatch')
    require(state['tests']=='NOT_RUN' and state['product_accepted'] is False,'product acceptance forbidden')
    n=result['progress']['completed_units']
    expected=next((s['path'] for s in schedule['shards'] if s['first_ordinal']<=n+1<=s['last_ordinal']),None)
    require(state['next_shard']==expected,'next shard mismatch')
    require(state['status'] in ('PAUSED','READY','IN_PROGRESS','PARTIAL','BLOCKED','COMPLETE'),'invalid status')
    if state['execution_paused']:
        require(state['status']=='PAUSED' and n==0 and attempts['total']==0 and state['claim'] is None and state['checkpoint'] is None,'execution while paused')
    else:
        require(state['status']!='PAUSED','invalid unpaused state')
        require((state['status']=='COMPLETE')==(n==len(rows)),'terminal status mismatch')
    return True

def snapshot(root,n=0):
    state=load(root,EXEC+'/STATE.json')
    raw=(root/state['schedule_index']).read_bytes()
    require(git_blob(raw)==state['schedule_index_blob'],'schedule index hash mismatch')
    schedule=json.loads(raw)
    rows=shards(root,schedule['shards'])
    require(digest(rows)==schedule['ordered_sha256'] and len(rows)==schedule['total_units'],'schedule materialization changed')
    entries=enumerate_rows(root,'ledger')
    attempts=enumerate_rows(root,'attempts')
    expected={f"{r['id']}.{ext}" for r in rows[:len(entries)] for ext in ('json','md')}
    path=root/EXEC/'records'
    actual={p.name for p in path.iterdir() if p.is_file()} if path.exists() else set()
    require(actual==expected,'missing or orphan DONE record')
    def record(id):
        return ((path/(id+'.json')).read_bytes(),(path/(id+'.md')).read_bytes())
    result=verify_records(schedule,rows,entries,record,state['status']=='COMPLETE')
    attempt_counts=check_attempts(rows,entries,attempts)
    validate_state(state,schedule,rows,result,attempt_counts)
    from review_transaction import validate_lifecycle
    events=enumerate_rows(root,'events')
    validate_lifecycle(state,rows,attempts,events,lambda p:(root/p).read_bytes())
    from review_transaction import validate_persisted_history
    validate_persisted_history(root,state,attempts,events,record)
    return dict(status='PASS',execution_status=state['status'],execution_paused=state['execution_paused'],plan_version=schedule['version'],schedule_sha256=schedule['ordered_sha256'],attempts=attempt_counts,verified=result,forecast=forecast(schedule,rows,len(entries),n)),rows,record

def build_index(rows,record,n):
    # Reconstructed from already verified exact record bytes, never from capsules.
    facts={};questions={};findings={};legacy={};evidence={}
    for u in rows[:n]:
        r=json.loads(record(u['id'])[0])
        for f in r['facts']:facts[f['fact_id']]={'unit_id':u['id'],**f}
        for kind,dest in (('questions',questions),('findings',findings),('legacy_dispositions',legacy)):
            for e in r[kind]:
                dest.setdefault(e['id'],[]).append({'unit_id':u['id'],**e})
        for i,e in enumerate(r['evidence'],1):evidence[f"EVR-{u['id']}-{i:03d}"]={'unit_id':u['id'],**e}
    return dict(facts=facts,questions=questions,findings=findings,legacy_dispositions=legacy,evidence=evidence)

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('workspace',type=Path);ap.add_argument('--forecast',type=int,default=0);ap.add_argument('--index-file',type=Path,help='Optional verified derived index, written outside repository')
    args=ap.parse_args();root=args.workspace.resolve()
    report,rows,record=snapshot(root,args.forecast)
    if args.index_file:
        out=args.index_file.resolve()
        require(not out.is_relative_to(root),'derived index must be written outside workspace')
        out.write_text(json.dumps(build_index(rows,record,report['verified']['progress']['completed_units']),ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
