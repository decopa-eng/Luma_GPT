#!/usr/bin/env python3
"""Post-freeze four-pass audit. Synthetic fixtures never enter execution history."""
import argparse,copy,json,re,time
from collections import Counter
from pathlib import Path
from check_review import load,require
from review_progress import candidate,verify_records,counters,forecast,sha,digest,id_digest,git_blob
from plan_workload import build,encoded
from plan_acceptance import make as acceptance,RUBRICS
from index_dependencies import make as dependencies
from verify_frozen_scope import verify
from verify_p10 import check_receipts,current_files,git
from execution_status import snapshot,build_index
from review_gateway import source_binding,source_output,context,wire,MAX_WIRE
from review_transaction import transaction
from rehearse_review import exercise
import tempfile
def baseline(root):
    p=load(root,'review/preparation/STATE.json');e=load(root,'review/execution/STATE.json');f=load(root,'review/execution/FREEZE.json')
    require(p['completed_rounds']==10 and p['execution_paused'] and e['execution_paused'] and e['status']=='PAUSED','user hold missing')
    require(e['revision']==e['attempts']['total']==e['progress']['completed_units']==0,'real progress not zero')
    require(e['claim'] is None and e['checkpoint'] is None,'unexpected owner')
    require(f['status']=='ACCEPTED' and f['schedule_sha256']==e['schedule_sha256'] and f['schedule_index_blob']==e['schedule_index_blob'] and f['baseline_commit']==e['baseline_commit'],'freeze binding')
    require(git_blob((root/e['schedule_index']).read_bytes())==e['schedule_index_blob'],'schedule index bytes')
    rs=[load(root,f'review/preparation/rounds/P{n:02d}.json') for n in range(1,11)]
    require([r['status'] for r in rs]==['DONE']*10,'receipt prefix')
    require(rs[9]['evidence']['audit']['conclusion']=='success' and rs[9]['evidence']['audit']['commit']==f['preactivation_audit']['commit'],'P10 proof')
    require(rs[9]['evidence']['audit']['verified_tool']['blob']==git_blob(git(root,'show',f["preactivation_audit"]["commit"]+':tools/verify_p10.py')),'P10 historical verifier')
    return p,e,f,rs
def full_plan(root):
    p,e,f,rs=baseline(root);n=check_receipts(root,rs[:9],p['baseline_commit'])
    # P09 tool receipt includes live equality: use historical checkout for old receipt
    # if a tool is deliberately superseded after freeze (see revised check below).
    sv=verify(root)
    b,_,_=build(root);d,_=dependencies(root);a,_=acceptance(root);x,s,rows=candidate(root)
    regen=sum(current_files(root,k) for k in (b,d,a,x))
    require(s['ordered_sha256']==f['schedule_sha256'] and s['total_units']==f['total_units']==1761,'plan order')
    require(s['scope']==f['scope'] and len(s['topic_roots'])==22 and len(s['legacy'])==13,'scope/obligations')
    require(sv['branch_entries']==1086 and sv['unique_blobs']==669 and sv['unique_lines']==78932 and sv['unique_bytes']==7559471,'source scope')
    report,actual,_=snapshot(root);require(rows==actual and report['verified']['progress']==counters(s,rows,0),'initial status')
    terminal=counters(s,rows,len(rows));require(terminal['completed_blobs']==669 and terminal['source_slices']==1460 and terminal['source_lines']==78932 and terminal['source_bytes']==7559471 and terminal['completed_topics']==22,'terminal totals')
    require(forecast(s,rows,0,1761)['remaining_units']==0,'forecast')
    delta=load(root,'review/delta/STATE.json');require(not delta['changes_included_in_active_baseline'],'delta admitted')
    return s,rows,dict(rounds=10,receipt_hash_checks=n,regenerated_files=regen,source_paths=1086,scope=s['scope'],units=len(rows),real_done=0)
def stress(s,rows):
    # Fully synthetic record payloads, real schedule. Independent one-pass union builder.
    entries=[];records={};ag={};hashes={};chain='0'*64
    def loc(part):return dict(baseline_commit=s['baseline_commit'],ref=part['ref'],path=part['path'],blob=part['blob'],line_start=part['first_line'],line_end=part['first_line'])
    first=loc(rows[0]['source']['slices'][0]);qid='Q-'+rows[0]['id']+'-001'
    last=rows[-1]['id'];sourcefacts=0;max_record=0
    for u in rows:
        uid=u['id'];r=dict(unit_id=uid,kind=u['kind'],status='DONE',tests='NOT_RUN',semantic_attestation=True,notes=f'review/execution/records/{uid}.md',capsule='SYNTHETIC TEST ONLY; never source evidence.',finding_ids=[],question_ids=[],evidence=[],slices=[],inputs=u['inputs'],schedule_sha256=s['ordered_sha256'],baseline_commit=s['baseline_commit'],facts=[],fact_refs=[],questions=[],findings=[],legacy_dispositions=[])
        if u['kind']=='READ':
            for part in u['source']['slices']:
                r['slices'].append(dict(part,verified=True,read=True,checks={k:dict(state='OBSERVED',analysis='Synthetic mechanical fixture; not an observation.',line=part['first_line']) for k in RUBRICS[u['profile']]},alias_notes={a:'Synthetic alias' for a in part['alias_paths']},branch_context='Synthetic fixture',continuation_note='Synthetic fixture'))
                r['facts'].append(dict(fact_id=f'FCT-{uid}-{len(r["facts"])+1:03d}',**{'class':'CONTRACT'},subject_id='SYNTHETIC',statement='Synthetic mechanical fixture only',source_locator=loc(part),authority_or_evidence_class='STATIC_SOURCE',limitations='Not factual; not persisted',related_ids=[]))
                sourcefacts+=1
        else:
            r.update(analysis='Synthetic reduction only',disposition='SUPPORTED_IN_SCOPE',open_items_accounted=True)
            if u['kind']=='CROSS':r['topic']=u['topic']
        if uid==rows[0]['id']:
            r['questions']=[dict(id=qid,op='OPEN',status='OPEN_REQUIRED_REVIEW',analysis='Synthetic deferred question',severity='MEDIUM',owner_unit=last,source_locator=first)];r['question_ids']=[qid]
        if uid==last:
            r['questions']=[dict(id=qid,op='DISPOSE',status='MISSING_EVIDENCE_DOCUMENTED',analysis='Synthetic closure',severity='MEDIUM',source_locator=first)];r['question_ids']=[qid]
        for id,owners in s['legacy'].items():
            if uid in owners:
                r['legacy_dispositions'].append(dict(id=id,status='MISSING_EVIDENCE_DOCUMENTED',analysis='Synthetic legacy fixture; no real disposition',source_locator=first));r['finding_ids'].append(id)
        local=[{f['fact_id'] for f in r['facts']},set(r['question_ids']),set(r['finding_ids'])]
        for i in u['inputs']:
            for dst,src in zip(local,ag[i]):dst.update(src)
        ag[uid]=local;r['cumulative_ids']=dict(zip(('facts','questions','findings'),map(id_digest,local)))
        r['input_record_hashes']=[dict(unit_id=i,record_sha256=hashes[i]) for i in u['inputs']]
        if u['kind'] in ('GATE','RECONCILE'):
            r['product_accepted']=False;r['mechanical_receipt']=dict(prefix_count=len(entries),prefix_chain=chain,inputs=r['input_record_hashes'],cumulative_ids=r['cumulative_ids'],product_accepted=False)
        raw=encoded(r);notes=b'SYNTHETIC TEST ONLY. No actual semantic review.\n'
        max_record=max(max_record,len(raw));hashes[uid]=sha(raw);records[uid]=(raw,notes)
        ent=dict(unit_id=uid,ordinal=u['ordinal'],status='DONE',record_sha256=sha(raw),notes_sha256=sha(notes))
        chain=digest(dict(previous=chain,unit_id=uid,record_sha256=ent['record_sha256'],notes_sha256=ent['notes_sha256']));ent['prefix_chain']=chain;entries.append(ent)
    begin=time.monotonic()
    result=verify_records(s,rows,entries,records.__getitem__,True)
    elapsed=round(time.monotonic()-begin,3)
    require(result['progress']['completed_units']==1761 and result['open_required']==0 and result['legacy_dispositions']==sum(len(v) for v in s['legacy'].values()),'full synthetic prefix')
    require(len(build_index(rows,records.__getitem__,len(rows))['facts'])==sourcefacts,'index total')
    return dict(synthetic_units=1761,synthetic_facts=sourcefacts,synthetic_legacy_dispositions=result['legacy_dispositions'],full_prefix_seconds=elapsed,max_fixture_record_bytes=max_record,real_credit=0)
def transport(root,s,rows):
    binding=source_binding(root);sizes=[];nextsizes=[];contexts=[];seen=set()
    # Test quote-heavy legal maximum capsule, not just empty/sample records.
    fake=encoded(dict(capsule='"'*1000))
    for u in rows:
        nextsizes.append(len(wire(dict(paused=True,claim=None,checkpoint=None,unit=u))))
        contexts.append(len(context(u,lambda _: (fake,b''),seen)))
        if u['kind']=='READ':sizes.append(len(source_output(root,u,binding)))
        seen.add(u['id'])
    ws=sorted((root/'.github/workflows').glob('*.yml'));auto=[]
    for p in ws:
        w=p.read_text()
        require('contents: read' in w and 'contents: write' not in w and 'runs-on: ubuntu-24.04' in w and not re.search(r'^\s*schedule:',w,re.M),'CI policy '+p.name)
        if re.search(r'^\s*push:',w,re.M):auto.append(p.name)
    require(set(auto)<= {'review-bridge.yml','audit-post-freeze.yml'} and 'review-bridge.yml' in auto,'automatic CI')
    return dict(source_units=len(sizes),max_source_wire=max(sizes),all_next=len(nextsizes),max_next_wire=max(nextsizes),all_context=len(contexts),max_context_wire=max(contexts),workflow_count=len(ws),automatic=auto,wire_cap=MAX_WIRE,profiles=dict(Counter(u['profile'] for u in rows if u['kind']=='READ')))
def hold_test(root):
    e=load(root,'review/execution/STATE.json');h=git(root,'rev-parse','HEAD').decode().strip()
    try:transaction(root,h,dict(action='CLAIM',expected_head=h,expected_revision=0,expected_unit=e['progress']['next_unit'],new_claim_id='audit-probe-001',owner='audit'))
    except ValueError as err:require('paused' in str(err),'unexpected hold rejection')
    else:raise ValueError('hold admitted claim')
def main():
    p=argparse.ArgumentParser();p.add_argument('workspace',type=Path);p.add_argument('mode',choices=('scope','records','operations','final'));a=p.parse_args();root=a.workspace.resolve()
    s,rows,out=full_plan(root)
    hold_test(root)
    out.update(status='PASS',mode=a.mode,hold='PASS',real_credit=0)
    if a.mode in ('records','final'):
        out['stress']=stress(s,rows)
        with tempfile.TemporaryDirectory(prefix='luma-audit-') as d:out['rehearsal']=exercise(root,Path(d))
    if a.mode in ('operations','final'):out['transport']=transport(root,s,rows)
    print(json.dumps(out,indent=2))
if __name__=='__main__':main()
