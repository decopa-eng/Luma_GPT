#!/usr/bin/env python3
"""P07 transaction planner: no working-tree mutations, no automatic push.
All transitions return an exact write set for ONE CAS commit by an authorized agent."""
import copy
import json
import re
from pathlib import Path
from check_review import require,load
from review_progress import digest,sha,git_blob,shards,verify_records
from execution_status import snapshot,enumerate_rows,check_attempts
from plan_workload import encoded
from plan_acceptance import nonempty

EXEC='review/execution'
HEX=re.compile(r'^[0-9a-f]{40}$')
TOKEN=re.compile(r'^[A-Za-z0-9][A-Za-z0-9_.-]{7,95}$')
def hexsha(s):return isinstance(s,str) and HEX.fullmatch(s) is not None
def token(s):return isinstance(s,str) and TOKEN.fullmatch(s) is not None
def cursor_max(u):
    return len(u.get('source',{}).get('slices',[])) if u['kind']=='READ' else len(u['inputs'])
def cursor_limit(u,index):
    if u['kind']=='READ':
        s=u['source']['slices'][index];return s['line_count']
    return 1
def cursor_ok(u,c):
    require(isinstance(c,dict) and set(c)=={'item','offset'},'invalid cursor shape')
    i,o=c['item'],c['offset'];n=cursor_max(u)
    require(type(i) is int and type(o) is int and 0<=i<=n and o>=0,'cursor range')
    require((i==n and o==0) or (i<n and o<cursor_limit(u,i)),'cursor not normalized')
    return i,o
def checkpoint_ok(u,cp,payload,schedule_hash):
    require(cp['unit_id']==u['id'] and cp['schedule_sha256']==schedule_hash,'checkpoint scope')
    require(sha(payload)==cp['sha256'],'checkpoint bytes changed')
    obj=json.loads(payload)
    require(obj['unit_id']==u['id'] and obj['schedule_sha256']==schedule_hash,'draft scope')
    require(obj['cursor']==cp['cursor'],'draft cursor mismatch')
    cursor_ok(u,cp['cursor'])
    require(nonempty(obj.get('notes')) and isinstance(obj.get('observations'),list),'checkpoint notes/observations required')
    require(nonempty(obj.get('remaining')),'checkpoint remaining work required')
    require(obj.get('tests')=='NOT_RUN' and obj.get('semantic_credit')==0,'checkpoint false credit')
    return True
def validate_lifecycle(state,rows,attempts,events,read_draft):
    """Replay ownership events; no lease timeout, no mutable history.
    A checkpoint cursor certifies saved draft position only, not semantic coverage."""
    revision=0;claim=None;cp=None;done=0;attempt_no=0;status='READY'
    used=set()
    for ev in events:
        revision+=1
        require(ev['revision']==revision and hexsha(ev['base_head']),'event revision/base')
        require(done<len(rows),'event after completion')
        u=rows[done]
        require(ev['unit_id']==u['id'],'wrong event unit')
        action=ev['action']
        if action in ('CLAIM','TAKEOVER'):
            new=ev['claim']
            require(token(new['id']) and new['id'] not in used and nonempty(new['owner']),'invalid/reused claim')
            require(new['unit_id']==u['id'] and new['generation']==revision and new['base_head']==ev['base_head'],'claim binding')
            if action=='CLAIM':
                require(claim is None and status in ('READY','PARTIAL','BLOCKED'),'already owned or unavailable')
            else:
                require(claim is not None and ev.get('prior_claim')==claim['id'],'stale takeover')
                require(nonempty(ev.get('authorization')) and nonempty(ev.get('reason')),'explicit takeover authorization required')
                require(attempt_no<len(attempts),'takeover missing attempt')
                a=attempts[attempt_no];attempt_no+=1
                require(a.get('claim_id')==claim['id'] and a.get('owner')==claim['owner'] and a['unit_id']==u['id'] and a['outcome']=='BLOCKED' and a.get('reason')==ev['reason'],'abandoned attempt mismatch')
                require(a.get('checkpoint')==cp,'abandoned checkpoint mismatch')
            used.add(new['id']);claim=new;status='IN_PROGRESS'
        elif action in ('CHECKPOINT','PARTIAL','BLOCKED','DONE'):
            require(claim is not None and ev.get('claim_id')==claim['id'] and ev.get('owner')==claim['owner'],'stale claim')
            if action=='CHECKPOINT':
                new=ev['checkpoint']
                require(new['path']==f'{EXEC}/drafts/{revision:06d}.json','checkpoint path')
                checkpoint_ok(u,new,read_draft(new['path']),state['schedule_sha256'])
                require(cp is None or cursor_ok(u,new['cursor'])>=cursor_ok(u,cp['cursor']),'checkpoint regression')
                cp=new
            else:
                require(attempt_no<len(attempts),'missing attempt')
                a=attempts[attempt_no];attempt_no+=1
                require(a['unit_id']==u['id'] and a.get('claim_id')==claim['id'] and a.get('owner')==claim['owner'] and a['outcome']==action,'attempt ownership mismatch')
                require(a.get('checkpoint')==cp,'attempt checkpoint mismatch')
                if action=='DONE':
                    require(ev.get('record_sha256')==a['record_sha256'],'DONE event hash')
                    done+=1;cp=None;status='COMPLETE' if done==len(rows) else 'READY'
                else:
                    require(nonempty(ev.get('reason')) and ev['reason']==a['reason'],'attempt reason')
                    require(action!='PARTIAL' or cp is not None,'partial requires durable checkpoint')
                    status=action
                claim=None
        else:raise ValueError('unknown lifecycle event')
    require(attempt_no==len(attempts) and done==state['progress']['completed_units'],'lifecycle ledger mismatch')
    require(state['revision']==revision,'state revision mismatch')
    require(state['claim']==claim and state['checkpoint']==cp,'state ownership/checkpoint mismatch')
    if state['execution_paused']:
        require(not events and not attempts and state['status']=='PAUSED','events while paused')
    else:
        require(state['status']==status,'state lifecycle status mismatch')
    return dict(revision=revision,claim=claim,checkpoint=cp,used_claim_ids=used)

def validate_persisted_history(root,state,attempts,events,read_record):
    # All historical draft files are content-bound, even after their unit closes.
    refs={e['checkpoint']['path'] for e in events if e['action']=='CHECKPOINT'}
    d=root/EXEC/'drafts'
    actual={str(p.relative_to(root)) for p in d.iterdir()} if d.exists() else set()
    require(actual==refs,'orphan or missing draft')
    for a in attempts:
        require(nonempty(a.get('owner')) and token(a.get('claim_id')),'attempt owner missing')
        if a['outcome']=='DONE':
            raw,_=read_record(a['unit_id'])
            r=json.loads(raw)
            require(r.get('claim_id')==a['claim_id'] and r.get('agent')==a['owner'],'persisted record ownership mismatch')
    if not state['execution_paused']:
        prep=load(root,'review/preparation/STATE.json')
        require(prep.get('completed_rounds')==10 and prep.get('execution_paused') is False,'P10 activation required')
        freeze=load(root,'review/execution/FREEZE.json')
        require(freeze.get('status')=='ACCEPTED' and freeze.get('schedule_sha256')==state['schedule_sha256'] and freeze.get('schedule_index_blob')==state['schedule_index_blob'] and freeze.get('baseline_commit')==state['baseline_commit'],'freeze binding mismatch')
    return True

def transaction(root,base_head,request):
    """Load verified snapshot and produce path -> bytes; caller must CAS exact base.
    No action permitted on paused candidate; P10 is the only activation authority."""
    require(hexsha(base_head),'invalid expected head')
    report,rows,read_record=snapshot(root)
    s=load(root,EXEC+'/STATE.json');schedule=load(root,s['schedule_index'])
    entries=enumerate_rows(root,'ledger');attempts=enumerate_rows(root,'attempts');events=enumerate_rows(root,'events')
    life=validate_lifecycle(s,rows,attempts,events,lambda p:(root/p).read_bytes())
    require(not s['execution_paused'] and s['status']!='COMPLETE','execution paused or complete')
    require(request.get('expected_revision')==s['revision'],'stale revision')
    require(request.get('expected_unit')==s['progress']['next_unit'],'stale unit')
    require(request.get('expected_head')==base_head,'stale HEAD')
    u=rows[len(entries)];uid=u['id'];rev=s['revision']+1;action=request['action']
    ev=dict(revision=rev,base_head=base_head,unit_id=uid,action=action)
    files={};s=copy.deepcopy(s)
    def write(path,obj):
        require(not (root/path).exists() or path==EXEC+'/STATE.json','immutable history overwrite')
        files[path]=encoded(obj)
    def attempt(outcome,reason=None,record_hash=None):
        a=dict(attempt_no=len(attempts)+1,unit_id=uid,claim_id=s['claim']['id'],owner=s['claim']['owner'],outcome=outcome,checkpoint=s['checkpoint'])
        if reason is not None:a['reason']=reason
        if record_hash is not None:a['record_sha256']=record_hash
        attempts.append(a);write(f'{EXEC}/attempts/{len(attempts):06d}.json',a)
    if action in ('CLAIM','TAKEOVER'):
        new=dict(id=request.get('new_claim_id'),owner=request.get('owner'),unit_id=uid,generation=rev,base_head=base_head)
        require(token(new['id']) and new['id'] not in life['used_claim_ids'] and nonempty(new['owner']),'invalid/reused claim')
        if action=='CLAIM':
            require(s['claim'] is None and s['status'] in ('READY','PARTIAL','BLOCKED'),'already owned')
        else:
            require(s['claim'] is not None and request.get('prior_claim')==s['claim']['id'],'stale takeover')
            require(nonempty(request.get('authorization')) and nonempty(request.get('reason')),'explicit authorization required')
            ev.update(prior_claim=s['claim']['id'],authorization=request['authorization'],reason=request['reason'])
            attempt('BLOCKED',request['reason'])
        ev['claim']=new;s['claim']=new;s['status']='IN_PROGRESS'
    else:
        require(action in ('CHECKPOINT','PARTIAL','BLOCKED','DONE'),'unknown action')
        cl=s['claim']
        require(cl is not None and request.get('claim_id')==cl['id'] and request.get('owner')==cl['owner'],'stale or wrong claim')
        ev.update(claim_id=cl['id'],owner=cl['owner'])
        if action=='CHECKPOINT':
            draft=request['draft'];raw=encoded(draft)
            cp=dict(unit_id=uid,schedule_sha256=s['schedule_sha256'],cursor=draft['cursor'],path=f'{EXEC}/drafts/{rev:06d}.json',sha256=sha(raw))
            checkpoint_ok(u,cp,raw,s['schedule_sha256'])
            require(s['checkpoint'] is None or cursor_ok(u,cp['cursor'])>=cursor_ok(u,s['checkpoint']['cursor']),'checkpoint regression')
            write(cp['path'],draft);s['checkpoint']=cp;ev['checkpoint']=cp
        elif action in ('PARTIAL','BLOCKED'):
            require(nonempty(request.get('reason')),'reason required')
            require(action!='PARTIAL' or s['checkpoint'] is not None,'partial requires saved checkpoint')
            ev['reason']=request['reason'];attempt(action,ev['reason'])
            s['claim']=None;s['status']=action
        else:
            r=copy.deepcopy(request['record']);notes=request['notes'].encode('utf-8')
            if request.get('derive_mechanical_fields') is True:
                from review_progress import completion_fields
                for k,v in completion_fields(schedule,rows,entries,read_record,r).items():
                    require(k not in r or r[k]==v,'provided mechanical field differs: '+k)
                    r[k]=v
            raw=encoded(r)
            require(r.get('claim_id')==cl['id'] and r.get('agent')==cl['owner'],'record claim mismatch')
            e=dict(unit_id=uid,ordinal=u['ordinal'],status='DONE',record_sha256=sha(raw),notes_sha256=sha(notes))
            e['prefix_chain']=digest(dict(previous=s['prefix_chain'],unit_id=uid,record_sha256=e['record_sha256'],notes_sha256=e['notes_sha256']))
            entries.append(e)
            result=verify_records(schedule,rows,entries,lambda id:(raw,notes) if id==uid else read_record(id))
            write(f'{EXEC}/ledger/{u["ordinal"]:06d}.json',e)
            write(f'{EXEC}/records/{uid}.json',r)
            path=f'{EXEC}/records/{uid}.md';require(not (root/path).exists(),'notes overwrite');files[path]=notes
            attempt('DONE',record_hash=e['record_sha256']);ev['record_sha256']=e['record_sha256']
            s['progress']=result['progress'];s['prefix_chain']=result['prefix_chain']
            s['next_shard']=next((x['path'] for x in schedule['shards'] if x['first_ordinal']<=len(entries)+1<=x['last_ordinal']),None)
            s['checkpoint']=None;s['claim']=None;s['status']='COMPLETE' if len(entries)==len(rows) else 'READY'
    s['revision']=rev;s['attempts']=check_attempts(rows,entries,attempts);events.append(ev)
    validate_lifecycle(s,rows,attempts,events,lambda p:files[p] if p in files else (root/p).read_bytes())
    write(f'{EXEC}/events/{rev:06d}.json',ev);write(EXEC+'/STATE.json',s)
    return dict(expected_head=base_head,expected_revision=rev-1,new_revision=rev,unit_id=uid,action=action,files=files)

def main():
    import argparse
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('workspace',type=Path);p.add_argument('--head',required=True);p.add_argument('--request',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();root=a.workspace.resolve();out=a.output.resolve()
    require(not out.is_relative_to(root) and not out.exists(),'output must be new and external')
    import subprocess
    actual=subprocess.check_output(['git','-C',str(root),'rev-parse','HEAD'],text=True).strip()
    require(actual==a.head and not subprocess.check_output(['git','-C',str(root),'status','--porcelain']),'exact clean checkout required')
    tx=transaction(root,a.head,json.loads(a.request.read_bytes()))
    payload={**tx,'files':[{ 'path':k,'sha256':sha(v),'content':v.decode('utf-8')} for k,v in sorted(tx['files'].items())]}
    out.write_bytes(encoded(payload));print(json.dumps({k:v for k,v in tx.items() if k!='files'}))
if __name__=='__main__':main()
