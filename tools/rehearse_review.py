#!/usr/bin/env python3
"""P09 rehearsal using actual immutable first two source assignments, in disposable Git.
No product execution, no live state mutation, no semantic credit."""
import argparse
import base64
from collections import Counter
import copy
import json
from pathlib import Path
import subprocess
import tempfile
import time
from check_review import require,load
from execution_status import snapshot,build_index
from review_progress import counters,digest,git_blob,sha,shards
from review_gateway import run,source_binding,source_output
from review_transaction import transaction
from review_publish import prepare,verify_commit
from review_bridge import execute,REQUEST,MAX_PROPOSAL
from plan_workload import encoded
from plan_acceptance import RUBRICS

# Explicit source-specific fixture observations, not generated generic checklists.
OBS={
 'AGENTS.md':[(3,'One local-first product; two classic ESP32 boards; HA MQTT and local microphone opt-in.'),(5,'Single state owner, bounded allocations, safe HAL leases; independent qualification and separate hardware permission.'),(7,'Unresolved conflicts stay open; canonical ADR0006 records only when affected.'),(12,'C++20 first-party, C low-level adapters; native ESP-IDF; exceptions/RTTI disabled.'),(17,'B01 development/build distinct from hardware/release; progress and evidence ledgers separate.')],
 'README.md':[(3,'One source tree and shared UX for two equal WS2812B 1D reference devices.'),(10,'Common esp32 image candidate, not qualified; separate checks for both boards and matched WLED comparison.'),(13,'Historical research does not override current owner scope.'),(26,'C++20 Native ESP-IDF; fixed-point DSP and ESP-DSP subject to qualification.'),(32,'Planning readiness and test ledger references are not product acceptance.')],
 'research/README.md':[(3,'Research index points to active V5 and dual-platform baseline.'),(3,'Navigation only; no independent normative requirements.'),(3,'Historical research explicitly preserved, not active scope.'),(3,'No implementation claim in this short index.'),(3,'No execution or acceptance evidence in this short index.')],
 'docs/architecture/README.md':[(3,'Approved LMA 2.0 and HA P0 direction, subordinate to shared V5 board scope.'),(28,'Cross-audit refines contracts and preserves mandatory A20/A27 gates.'),(39,'ADR0006 defines method; actual implementation/qualification status in linked ledgers.'),(23,'Machine dependency graph is indexed; source enforcement is distinct.'),(25,'Design DAG/fixture results are historical design checks, not build or hardware evidence.')],
 'docs/architecture/DECISION_AUTHORITY.md':[(8,'Owner explicit current scope, constitution and approved ADR have precedence.'),(11,'Applicable P0 gates on both boards; A20/A27 mandatory, 100 effects not quota.'),(5,'ADR0080 replaces C3 inventory; no independent pin/power/eFuse/backup confirmation.'),(19,'C++20 Native ESP-IDF binding; exact SDK/resource qualification separate.'),(24,'Static task plan, progress status and evidence authority separate; B01 does not authorize flash/release.')],
}
def git(root,*args):
    return subprocess.check_output(['git','-C',str(root),*args],stderr=subprocess.PIPE).decode().strip()
def put(root,p,obj):
    dest=root/p;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(encoded(obj))
def decode_frames(lines):
    h=lines[0].split();fields=dict(x.split('=',1) for x in h[1:])
    require(h[0]=='LGRP_TRANSPORT_V1' and len(lines)==int(fields['chunks'])+1,'frame header')
    parts=[]
    for i,line in enumerate(lines[1:],1):
        tag,seq,payload=line.split(' ',2)
        require(tag=='LGRP_CHUNK' and seq==f'{i}/{len(lines)-1}','frame sequence')
        parts.append(payload)
    raw=base64.b64decode(''.join(parts),validate=True)
    require(len(raw)==int(fields['bytes']) and sha(raw)==fields['sha256'],'frame integrity')
    return raw
def exercise(origin,root):
    start=time.monotonic()
    initial,all_rows,_=snapshot(origin)
    require(initial['execution_paused'] and initial['verified']['progress']['completed_units']==0,'real candidate not paused')
    sch0=load(origin,'review/execution-candidate/INDEX.json')
    # Fetch local pinned Git objects, no remote configured, no live writes.
    git(root,'init','-b','main')
    git(root,'fetch','--no-tags',str(origin),'HEAD',sch0['baseline_commit'])
    git(root,'checkout','-B','main',git(origin,'rev-parse','HEAD'))
    git(root,'config','user.name','P09 isolated rehearsal')
    git(root,'config','user.email','fixture@example.invalid')
    require(not git(root,'remote'),'unexpected remote')
    rows=copy.deepcopy(all_rows[:2])
    require([r['id'] for r in rows]==['R3-0001','R3-0002'],'fixture source assignments changed')
    for uid,kind,inputs in [('FIX-CROSS','CROSS',['R3-0001','R3-0002']),('FIX-ROLLUP','ROLLUP',['R3-0001','R3-0002','FIX-CROSS']),('FIX-GATE','GATE',['FIX-ROLLUP']),('FIX-FINAL','RECONCILE',['FIX-GATE'])]:
        rows.append(dict(id=uid,kind=kind,phase='01' if kind!='RECONCILE' else '10',ordinal=len(rows)+1,predecessor=rows[-1]['id'],inputs=inputs,source_credit=0,**({'topic':'FIX-TOPIC'} if kind=='CROSS' else {})))
    path='review/execution-candidate/fixture-units.json'
    raw=encoded(rows);put(root,path,rows)
    sch=dict(sch0,version='P09-DISPOSABLE-FIXTURE',ordered_sha256=digest(rows),total_units=len(rows),counts=dict(Counter(u['kind'] for u in rows)),topic_roots={'FIX-TOPIC':'FIX-CROSS'},legacy={'LG-FIXTURE':['FIX-CROSS']},shards=[dict(path=path,count=len(rows),first_ordinal=1,last_ordinal=len(rows),sha256=sha(raw))])
    idx='review/execution-candidate/INDEX.json';put(root,idx,sch)
    st=load(root,'review/execution/STATE.json')
    st.update(plan_version=sch['version'],schedule_index_blob=git_blob(encoded(sch)),schedule_sha256=sch['ordered_sha256'],execution_paused=False,status='READY',progress=counters(sch,rows,0),next_shard=path)
    put(root,'review/execution/STATE.json',st)
    put(root,'review/preparation/STATE.json',dict(completed_rounds=10,execution_paused=False,fixture_only=True))
    put(root,'review/execution/FREEZE.json',dict(status='ACCEPTED',schedule_sha256=sch['ordered_sha256'],schedule_index_blob=st['schedule_index_blob'],baseline_commit=sch['baseline_commit'],fixture_only=True))
    git(root,'add','review');git(root,'commit','-m','Synthetic P09 isolated activation only')
    caps=[];proposal_sizes=[];record_sizes=[];notes_sizes=[];actions=[];negative=[]
    def current():return load(root,'review/execution/STATE.json')
    def request(action,**kw):
        s=current();return dict(action=action,expected_revision=s['revision'],expected_unit=s['progress']['next_unit'],**kw)
    def bridge(kind,**kw):
        h=git(root,'rev-parse','HEAD')
        put(root,REQUEST,dict(schema=1,expected_parent=h,kind=kind,**kw))
        git(root,'add',REQUEST);git(root,'commit','-m','Isolated fixture request')
        j=git(root,'rev-parse','HEAD');raw=decode_frames(execute(root,j))
        return j,raw,json.loads(raw)
    def apply(action,**kw):
        req=request(action,**kw)
        j,raw,p=bridge('proposal',transaction=req)
        proposal_sizes.append(len(raw))
        require(p['expected_head']==j and p['action']==action,'proposal scope')
        local=transaction(root,j,dict(req,expected_head=j))
        require({e['path']:e['content'].encode() for e in p['tree_elements']}==local['files'],'bridge proposal mismatch')
        receipt=verify_commit(root,local,p['proposed_commit'])
        require(receipt['tree']==p['tree'] and receipt['files']==p['files'],'proposal receipt')
        git(root,'update-ref','refs/heads/main',p['proposed_commit'],j)
        git(root,'reset','--hard',p['proposed_commit'])
        actions.append(action)
        return snapshot(root)[0]
    def reject(label,action,**kw):
        h=git(root,'rev-parse','HEAD');before=current()
        try:transaction(root,h,dict(request(action,**kw),expected_head=h))
        except ValueError:negative.append(label)
        else:raise ValueError('accepted negative '+label)
        require(current()==before and git(root,'rev-parse','HEAD')==h,'negative mutated state')
    def own():return dict(claim_id=current()['claim']['id'],owner=current()['claim']['owner'])
    def claim(id,owner):apply('CLAIM',new_claim_id=id,owner=owner)
    # First actual source query through full framed bridge.
    claim('p09-agent-a','fixture-a')
    _,raw,src=bridge('query',action='source');caps.append(len(raw))
    require(src['unit_id']=='R3-0001' and src['verified'] and len(src['slices'])==3,'first source')
    for s,part in zip(rows[0]['source']['slices'],src['slices']):
        require(sha(part['text'].encode())==part['chunk_sha256'] and part['blob']==s['blob'],'first source integrity')
    draft=dict(unit_id='R3-0001',schedule_sha256=sch['ordered_sha256'],cursor=dict(item=1,offset=0),notes='Fixture: AGENTS.md owner scope and safety rules reviewed; README and research navigation remaining.',observations=['AGENTS.md L3, L5, L12, L17'],remaining='Read the other two files and reconcile scope; no semantic production credit.',tests='NOT_RUN',semantic_credit=0)
    apply('CHECKPOINT',draft=draft,**own())
    reject('checkpoint regression','CHECKPOINT',draft=dict(draft,cursor=dict(item=0,offset=0)),**own())
    apply('PARTIAL',reason='Synthetic interruption',**own())
    require(current()['progress']['completed_units']==0,'partial credit')
    claim('p09-agent-b','fixture-b')
    _,_,saved=bridge('query',action='draft')
    require(json.loads(saved['text'])==draft,'checkpoint restart')
    apply('TAKEOVER',prior_claim='p09-agent-b',new_claim_id='p09-agent-c',owner='fixture-c',authorization='synthetic fixture authorization only',reason='Synthetic takeover')
    reject('stale claimant','BLOCKED',claim_id='p09-agent-b',owner='fixture-b',reason='stale')
    require(current()['checkpoint']['cursor']==draft['cursor'],'takeover lost checkpoint')
    qid='Q-R3-0001-001'
    def loc(s,line):return dict(baseline_commit=sch['baseline_commit'],ref=s['ref'],path=s['path'],blob=s['blob'],line_start=line,line_end=line)
    first_loc=loc(rows[0]['source']['slices'][0],3)
    def base(u):
        return dict(unit_id=u['id'],kind=u['kind'],status='DONE',tests='NOT_RUN',semantic_attestation=True,notes=f"review/execution/records/{u['id']}.md",capsule='Isolated rehearsal; no product acceptance.',finding_ids=[],question_ids=[],evidence=[],slices=[],inputs=u['inputs'],schedule_sha256=sch['ordered_sha256'],baseline_commit=sch['baseline_commit'],facts=[],fact_refs=[],questions=[],findings=[],legacy_dispositions=[],claim_id=own()['claim_id'],agent=own()['owner'])
    for i,u in enumerate(rows):
        if i>0:claim(f'p09-claim-{i:03d}','fixture-c')
        r=base(u);notes=['# P09 disposable fixture — '+u['id'],'This record is only an isolated workflow rehearsal, not live semantic credit.']
        if u['kind']=='READ':
            source=json.loads(run(root,'source'));caps.append(len(encoded(source)))
            require(source['unit_id']==u['id'],'source next unit')
            for s,p in zip(u['source']['slices'],source['slices']):
                obs=OBS[s['path']];lines=p['text'].split('\n')
                require(len(obs)==len(RUBRICS[u['profile']]),'rubric fixture coverage')
                checks={}
                for k,(line,analysis) in zip(RUBRICS[u['profile']],obs):
                    require(s['first_line']<=line<=s['last_line'] and lines[line-s['first_line']].strip(),'source anchor empty')
                    state='NOT_APPLICABLE' if s['path']=='research/README.md' and k in ('normative_requirements','implementation_mapping','acceptance_limits') else 'OBSERVED'
                    checks[k]=dict(state=state,analysis=analysis,line=line)
                    notes.append(f"{s['path']}:{line} — {analysis}")
                    r['facts'].append(dict(fact_id=f"FCT-{u['id']}-{len(r['facts'])+1:03d}",**{'class':'AUTHORITY'},subject_id=k,statement=analysis,source_locator=loc(s,line),authority_or_evidence_class='STATIC_SOURCE',limitations='Scoped document observation; not execution or product proof.',related_ids=[]))
                r['slices'].append(dict(s,verified=True,read=True,checks=checks,alias_notes={p:'Identical content; path context retained.' for p in s['alias_paths']},branch_context='Frozen dev source',continuation_note='Complete assigned file.'))
            r['capsule']='; '.join(x['statement'] for x in r['facts'][:5])
            if i==0:
                r['question_ids']=[qid];r['questions']=[dict(id=qid,op='OPEN',status='OPEN_REQUIRED_REVIEW',analysis='Do decision authority records distinguish historical inventory from active board scope?',severity='MEDIUM',owner_unit='FIX-CROSS',source_locator=first_loc)]
        else:
            ctx=json.loads(run(root,'context'));require([x['unit_id'] for x in ctx['inputs']]==u['inputs'],'context lineage')
            r.update(analysis='Fixture cross/aggregate: document authority and actual evidence remain distinct.',disposition='SUPPORTED_IN_SCOPE',open_items_accounted=True)
            if u['kind']=='CROSS':
                _,_,due=bridge('query',action='obligations')
                require(due['due_count']==2 and due['next_offset'] is None,'due obligation count')
                items=json.loads(due['text']);require({x['id'] for x in items}=={qid,'LG-FIXTURE'},'due obligations missing')
                r.update(topic=u['topic'],question_ids=[qid],finding_ids=['LG-FIXTURE'],questions=[dict(id=qid,op='DISPOSE',status='RESOLVED_SOURCE_SUPPORTED',analysis='Decision authority L5 explicitly replaces C3 inventory; L8-L12 establish precedence.',severity='MEDIUM',source_locator=loc(rows[1]['source']['slices'][1],5))],legacy_dispositions=[dict(id='LG-FIXTURE',status='MISSING_EVIDENCE_DOCUMENTED',analysis='Synthetic legacy obligation: documentation does not establish physical qualification.',source_locator=loc(rows[1]['source']['slices'][1],5))])
                missing=copy.deepcopy(r);missing['legacy_dispositions']=[]
                reject('missing legacy disposition','DONE',record=missing,notes='fixture',derive_mechanical_fields=True,**own())
                missing=copy.deepcopy(r);missing['questions']=[]
                reject('undisposed due question','DONE',record=missing,notes='fixture',derive_mechanical_fields=True,**own())
            if u['kind'] in ('GATE','RECONCILE'):r['product_accepted']=False
        notes='\n\n'.join(notes)+'\n'
        if i==0:
            bad=copy.deepcopy(r);bad['slices'][0]['read']=False
            reject('unread slice','DONE',record=bad,notes=notes,derive_mechanical_fields=True,**own())
            bad=copy.deepcopy(r);bad['cumulative_ids']={}
            reject('forged mechanical fields','DONE',record=bad,notes=notes,derive_mechanical_fields=True,**own())
        record_sizes.append(len(encoded(r)));notes_sizes.append(len(notes.encode()))
        apply('DONE',record=r,notes=notes,derive_mechanical_fields=True,**own())
    report,actual,reader=snapshot(root)
    require(report['execution_status']=='COMPLETE' and report['verified']['progress']['completed_units']==6,'reconciliation')
    require(report['attempts']==dict(total=8,DONE=6,PARTIAL=1,BLOCKED=1),'attempt counters')
    require(report['verified']['open_required']==0 and report['verified']['legacy_dispositions']==1,'issue reconciliation')
    idx=build_index(actual,reader,6);require(len(idx['facts'])==25 and len(idx['questions'])==1 and len(idx['legacy_dispositions'])==1,'derived index')
    # Whole-record paginated reassembly across actual persisted record.
    raw,_=reader('R3-0001');pos=0;out=b''
    while pos<len(raw):
        p=json.loads(run(root,'record',record_id='R3-0001',offset=pos))
        require(p['sha256']==sha(raw),'record page digest')
        out+=p['text'].encode();pos=p['end']
    require(out==raw,'record paging loss')
    require(git(root,'remote')=='','fixture acquired remote')
    final,_,_=snapshot(origin);require(final==initial,'real paused state changed')
    return dict(status='PASS',fixture_units=6,actual_source_read_units=2,actual_source_lines=117,actual_source_slices=5,source_facts=len(idx['facts']),attempts=report['attempts'],actions=dict(Counter(actions)),negative_cases=negative,legacy_fixture_disposition=1,open_required=0,record_paging='PASS',due_obligation_query='PASS',max_proposal_bytes=max(proposal_sizes),proposal_cap=MAX_PROPOSAL,max_draft_record_bytes=max(record_sizes),max_notes_bytes=max(notes_sizes),elapsed_seconds=round(time.monotonic()-start,3),real_semantic_credit=0,real_execution_paused=True,source_executed=False)
def main():
    p=argparse.ArgumentParser();p.add_argument('workspace',type=Path);a=p.parse_args()
    with tempfile.TemporaryDirectory(prefix='luma-p09-') as d:
        print(json.dumps(exercise(a.workspace.resolve(),Path(d)),indent=2))
if __name__=='__main__':main()
