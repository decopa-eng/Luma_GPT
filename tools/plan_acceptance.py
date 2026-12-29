#!/usr/bin/env python3
"""P05: exact bounded semantic work assignments and review record contract.
Generates a paused candidate overlay; no source execution or semantic credit.
"""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
from check_review import load, require
from plan_workload import digest, encoded

OUT='review/acceptance'
FAN_IN=6
CAPSULE_BYTES=1000
EXTRA_CONTEXT_BYTES=4096
RUBRICS={
 'code':['purpose_interface','algorithm_state','invariants_bounds','ownership_lifetime','failure_safety','dependencies_integration','evidence_limits'],
 'test':['subject_contract','setup_inputs','oracle_assertions','negative_boundary_cases','registration_environment','coverage_limitations','execution_evidence'],
 'decision':['authority_scope','normative_requirements','supersession_conflict','implementation_mapping','acceptance_limits'],
 'history':['provenance_context','claims_assumptions','active_vs_historical','evidence_scope','remaining_questions'],
 'data':['schema_fields_units','validation_constraints','identity_authority','consumers_dependencies','candidate_vs_measured','compatibility_errors'],
}
TOPIC_QUESTIONS={
 'X01':'Reconcile board identities, target/revision candidates, historical C3 and independent qualification.',
 'X02':'Distinguish binding language rules from SDK candidates and actual resolved build evidence.',
 'X03':'Trace command admission, sole owner, epoch/fence, protection OFF and scene commit.',
 'X04':'Trace reservation and release, peak budgets, pacing, power admission and unmeasured limits.',
 'X05':'Trace lease ownership, DMA/RMT stop/ACK, stale completion, quarantine and physical proof.',
 'X06':'Trace local consent, mute veto, ingress/stop, DSP scaling and actual backend integration.',
 'X07':'Trace registry, geometry mapping, effect preparation, frame pacing, rendering and product limits.',
 'X08':'Trace HA/MQTT authorization, session/ACK, retained state, fragment/native reception and real broker gap.',
 'X09':'Trace preset IDs, transactional storage, history/undo, authorization and scene admission.',
 'X10':'Trace signed intent, admission, inactive image, journal, handoff/rollback and external trust.',
 'X11':'Distinguish portable root, qualification composition, native adapters and P0 product gaps.',
 'X12':'Compare design dependency policy, source includes, effective build graph and guard evidence.',
 'X13':'Compare test registration, oracles, mutations, skip/optimization risks and historical test evidence.',
 'X14':'Reconcile task scope, status, blockers, risk, gate and evidence authority without false closure.',
 'X15':'Compare SDK/profile/argv proofs, reproducibility, size results and unmeasured target performance.',
 'X16':'Distinguish historical research, adopted requirements and actual matched WLED evidence.',
 'X17':'Trace security/privacy, provenance/license, consent, physical and release authorization gates.',
 'X18':'Compare independent ACK repair with active implementation and identify equivalence limits.',
 'X19':'Map P0 local UI/API, UX, timers/automation and real implementation gaps.',
 'X20':'Separate host/native/physical HIL, benchmark, resource targets and final qualification.',
 'X21':'Map feature priority, parity, deferred/rejected scope and work-package ownership.',
 'X22':'Separate virtual device model, diagnostics and actual fault/recovery guarantees.',
}
DISPOSITIONS=('SUPPORTED_IN_SCOPE','CONTRADICTED','MISSING_EVIDENCE','UNRESOLVED_CONFLICT','NOT_APPLICABLE')
EVIDENCE_CLASSES=('DESIGN','STATIC_SOURCE','HISTORICAL_HOST','HISTORICAL_NATIVE_BUILD','HISTORICAL_PHYSICAL','OWNER_REPORT','MISSING','UNKNOWN')
def length(s):return len(s.encode('utf-8'))
def nonempty(s):return isinstance(s,str) and bool(s.strip())
def check_capsule(s):
    require(nonempty(s) and length(s)<=CAPSULE_BYTES,'missing or oversized capsule')
def validate_record(unit,record,source_package=None):
    """Structural minimum; semantic correctness still needs reviewer judgment.
    P06/P07 bind ledger hashes, Q/LG ownership, exact claim and evidence receipts.
    """
    require(record.get('unit_id')==unit['id'] and record.get('kind')==unit['kind'],'record identity mismatch')
    require(record.get('status')=='DONE' and record.get('tests')=='NOT_RUN','review only: DONE and NOT_RUN required')
    require(record.get('semantic_attestation') is True,'reviewer attestation missing')
    require(nonempty(record.get('notes')),'technical notes reference missing')
    check_capsule(record.get('capsule'))
    for k in ('finding_ids','question_ids','evidence'):
        require(isinstance(record.get(k),list),k+' missing')
    for e in record['evidence']:
        require(e.get('class') in EVIDENCE_CLASSES and nonempty(e.get('scope')) and nonempty(e.get('locator')),'unclassified evidence')
        require(e.get('observed_result') in ('PASS_RECORDED','FAIL_RECORDED','NOT_RUN_RECORDED','NOT_APPLICABLE','UNKNOWN'),'historical result missing')
        require(e.get('executed_this_turn') is False,'review is not execution')
        if e['observed_result']=='PASS_RECORDED':
            require(e['class'] in ('HISTORICAL_HOST','HISTORICAL_NATIVE_BUILD','HISTORICAL_PHYSICAL'),'PASS needs scoped historical execution evidence')
    if unit['kind']=='READ':
        require(source_package and source_package['id']==unit['id'],'source assignment missing')
        got=record.get('slices');want=source_package['slices']
        require(isinstance(got,list) and len(got)==len(want),'slice record coverage')
        for g,s in zip(got,want):
            require(all(g.get(k)==s[k] for k in ('blob','ref','path','start','end','first_line','last_line','line_count')),'exact source locator mismatch')
            require(g.get('verified') is True and g.get('read') is True,'unverified or unread source')
            checks=g.get('checks',{})
            require(set(checks)==set(RUBRICS[source_package['profile']]),'rubric coverage')
            for k,v in checks.items():
                require(v.get('state') in ('OBSERVED','NOT_APPLICABLE','OPEN') and nonempty(v.get('analysis')),'empty rubric analysis')
                require(type(v.get('line')) is int and s['first_line']<=v['line']<=s['last_line'],'rubric source line missing')
                if v['state']=='OPEN':require(nonempty(v.get('question_id')) and v['question_id'] in record['question_ids'],'open rubric must link Q-ID')
            aliases=g.get('alias_notes',{})
            require(set(aliases)==set(s.get('alias_paths',[])) and all(nonempty(v) for v in aliases.values()),'alias coverage')
            require(nonempty(g.get('branch_context')),'branch role missing')
            require(nonempty(g.get('continuation_note')),'continuation or file end note missing')
        require(not record.get('inputs'),'READ has no reduction inputs')
    else:
        require(record.get('slices')==[],'nonread cannot credit source')
        require(record.get('inputs')==unit['inputs'],'exact ordered input IDs missing')
        require(nonempty(record.get('analysis')),'comparison/rollup analysis missing')
        require(record.get('disposition') in DISPOSITIONS,'disposition missing')
        require(record.get('open_items_accounted') is True,'open-item preservation missing')
        if unit['kind']=='CROSS':
            require(record.get('topic')==unit['topic'],'cross topic mismatch')
        if unit['kind'] in ('GATE','RECONCILE'):
            require(record.get('mechanical_receipt') and record.get('product_accepted') is False,'gate must cite receipt, never product PASS')
    return True
def group_units(inputs,create):
    """At most six inputs per unit, no duplicate consumption; carry singleton."""
    require(inputs and len(set(inputs))==len(inputs),'empty or duplicated input group')
    level=list(inputs)
    while len(level)>FAN_IN:
        next_level=[]
        for i in range(0,len(level),FAN_IN):
            batch=level[i:i+FAN_IN]
            next_level.append(create(batch,False) if len(batch)>1 else batch[0])
        level=next_level
    return create(level,True)
def make(root):
    scope=load(root,'review/baseline/SCOPE.json')
    plan=load(root,'review/plan-v3/INDEX.json')
    order=load(root,'review/dependencies/ORDERING.json')
    topics=load(root,'review/dependencies/CROSS-REVIEW-ASSIGNMENTS.json')['topics']
    p04=load(root,'review/preparation/rounds/P04.json')
    for item in p04['overlay_files']+p04['index_files']:
        raw=(root/item['path']).read_bytes()
        require(len(raw)==item['bytes'] and hashlib.sha1(b'blob '+str(len(raw)).encode()+b'\0'+raw).hexdigest()==item['blob'],'P04 receipt mismatch '+item['path'])
    packages=[]
    for ph in plan['phases']:
        for sh in ph['shards']:
            raw=(root/sh['path']).read_bytes()
            require(hashlib.sha256(raw).hexdigest()==sh['sha256'],'candidate shard changed')
            packages.extend(json.loads(raw))
    require(digest(packages)==plan['ordered_sha256']==order['base_ordered_sha256'],'candidate identity')
    byid={p['id']:p for p in packages}
    ordered=order['ordered_package_ids'];require(len(ordered)==len(byid)==len(set(ordered)) and set(ordered)==set(byid),'not permutation')
    pos={id:i for i,id in enumerate(ordered)}
    promoted={p['id'] for p in order['promoted']}
    def phase(id):return '01' if id in promoted else byid[id]['phase']
    source_owner=defaultdict(list)
    for id in ordered:
        p=byid[id]
        for s in p['slices']:source_owner[s['blob']].append(id)
    topic_sources={};topic_phase={}
    for topic in topics:
        ids=set()
        for a in topic['anchors']:
            owned=source_owner[a['blob']]
            require(owned and set(owned)=={p['id'] for p in packages if any(s['blob']==a['blob'] for s in p['slices'])},'anchor coverage')
            require(a['first_package'] in owned and a['last_package'] in owned,'anchor boundary mismatch')
            ids.update(owned)
        exact=sorted(ids,key=pos.get)
        require(exact and exact[-1]==topic['eligible_after'],'topic eligibility mismatch')
        topic_sources[topic['id']]=exact;topic_phase[topic['id']]=phase(exact[-1])
    require(set(topic_sources)==set(TOPIC_QUESTIONS),'topic coverage mismatch')
    units=[];roots={};phase_roots=[];phase_rows=[];known=set();next_ids=Counter()
    def append(u):
        require(u['id'] not in known,'duplicate unit')
        require(all(x in known for x in u['inputs']),'future or missing input')
        require(len(u['inputs'])<=FAN_IN and len(set(u['inputs']))==len(u['inputs']),'input cap/duplicate')
        u['ordinal']=len(units)+1
        u['predecessor']=units[-1]['id'] if units else None
        u['capsule_max_bytes']=CAPSULE_BYTES
        u['supplemental_context_max_bytes']=EXTRA_CONTEXT_BYTES
        units.append(u);known.add(u['id']);return u['id']
    def reduction(kind,ph,prefix,topic=None):
        def create(inputs,root_node):
            next_ids[prefix]+=1
            u=dict(id=f'{prefix}-{next_ids[prefix]:03d}',kind=kind,phase=ph,inputs=inputs,root=root_node,source_credit=0)
            if topic:u.update(topic=topic,question=TOPIC_QUESTIONS[topic])
            return append(u)
        return create
    for ph in order['phases']:
        phase_id=ph['phase'];start=len(units)
        base=[id for id in ordered if phase(id)==phase_id]
        gate=base[-1]
        require(byid[gate]['kind'] in ('GATE','RECONCILE'),'missing gate')
        reads=[]
        for id in base[:-1]:
            p=byid[id];require(p['kind']=='READ','nonread before gate')
            require(all(d in known for d in p['continuation_dependencies']),'split file reordered')
            append(dict(id=id,kind='READ',phase=phase_id,profile=p['profile'],inputs=[],source_credit=p['planned_lines'],source_bytes=p['planned_bytes'],source_package=id,continuation_dependencies=p['continuation_dependencies']))
            reads.append(id)
        cross_roots=[]
        for topic in topics:
            id=topic['id']
            if topic_phase[id]!=phase_id:continue
            roots[id]=group_units(topic_sources[id],reduction('CROSS',phase_id,'C-'+id,id))
            cross_roots.append(roots[id])
        if phase_id!='10':
            all_inputs=reads+cross_roots
            phase_root=group_units(all_inputs,reduction('ROLLUP',phase_id,'A'+phase_id))
            append(dict(id=gate,kind='GATE',phase=phase_id,inputs=[phase_root],source_credit=0,phase_read_count=len(reads),phase_cross_topics=[id for id in roots if topic_phase[id]==phase_id]))
            phase_roots.append(gate)
        else:
            require(not reads and not cross_roots and len(phase_roots)==9,'final phase inputs')
            final_root=group_units(phase_roots,reduction('ROLLUP',phase_id,'A10'))
            append(dict(id=gate,kind='RECONCILE',phase=phase_id,inputs=[final_root],source_credit=0,required_topic_roots=roots.copy()))
        phase_rows.append(dict(phase=phase_id,first_ordinal=start+1,last_ordinal=len(units),counts=dict(Counter(u['kind'] for u in units[start:]))))
    require(set(roots)==set(TOPIC_QUESTIONS),'missing topic root')
    require({u['id'] for u in units if u['kind'] in ('READ','GATE','RECONCILE')}==set(byid),'lost base unit')
    require([u['id'] for u in units if u['id'] in byid]==ordered,'base order changed')
    totals=scope['totals']
    require(sum(u['source_credit'] for u in units)==totals['unique_lf_lines'],'line credit changed')
    require(sum(u.get('source_bytes',0) for u in units)==totals['unique_bytes'],'byte credit changed')
    lookup={u['id']:u for u in units}
    def leaves(id):
        u=lookup[id]
        if u['kind']=='READ':return [id]
        return [v for x in u['inputs'] for v in leaves(x)]
    for topic,root_id in roots.items():
        require(leaves(root_id)==topic_sources[topic],'cross source loss or duplicate')
    for ph in phase_rows[:-1]:
        phase_id=ph['phase'];gate=next(u for u in units if u['phase']==phase_id and u['kind']=='GATE')
        require(set(leaves(gate['id']))=={u['id'] for u in units if u['kind']=='READ' and u['phase']==phase_id}|{x for topic in roots if topic_phase[topic]==phase_id for x in topic_sources[topic]},'phase rollup leaf mismatch')
    require(set(leaves(units[-1]['id']))=={u['id'] for u in units if u['kind']=='READ'},'final coverage missing')
    files={};shards=[]
    for i in range(0,len(units),32):
        batch=units[i:i+32];path=f'{OUT}/units-{i//32+1:03d}.json'
        raw=encoded(batch);files[path]=raw
        shards.append(dict(path=path,count=len(batch),first_ordinal=batch[0]['ordinal'],last_ordinal=batch[-1]['ordinal'],sha256=hashlib.sha256(raw).hexdigest()))
    files[f'{OUT}/TOPICS.json']=encoded([dict(id=t['id'],title=t['title'],question=TOPIC_QUESTIONS[t['id']],anchors=t['anchors'],source_packages=topic_sources[t['id']],root=roots[t['id']],phase=topic_phase[t['id']]) for t in topics])
    files[f'{OUT}/RUBRICS.json']=encoded(dict(schema=1,rubrics=RUBRICS,dispositions=DISPOSITIONS,evidence_classes=EVIDENCE_CLASSES,capsule_max_bytes=CAPSULE_BYTES,input_max_count=FAN_IN,input_capsules_max_bytes=FAN_IN*CAPSULE_BYTES,supplemental_context_max_bytes=EXTRA_CONTEXT_BYTES,semantic_attestation_required=True,tests='NOT_RUN'))
    report=dict(schema=1,status='PROVISIONAL_PAUSED',version='LGRP-P05-ACCEPTANCE',base_plan=plan['version'],base_plan_hash=plan['ordered_sha256'],baseline_id=scope['baseline_id'],baseline_commit=scope['baseline_commit'],total_units=len(units),counts=dict(Counter(u['kind'] for u in units)),unique_blobs=totals['unique_blobs'],lines=totals['unique_lf_lines'],bytes=totals['unique_bytes'],source_slices=plan['total_slices'],topic_roots=roots,phase_rows=phase_rows,fan_in=FAN_IN,capsule_bytes=CAPSULE_BYTES,max_capsule_input_bytes=FAN_IN*CAPSULE_BYTES,ordered_sha256=digest(units),shards=shards,related_files=[dict(path=k,sha256=hashlib.sha256(v).hexdigest()) for k,v in files.items() if k.endswith(('TOPICS.json','RUBRICS.json'))],semantic_credit=0,source_executed=False)
    files[f'{OUT}/INDEX.json']=encoded(report)
    return files,report
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('workspace',type=Path);ap.add_argument('--write',action='store_true');args=ap.parse_args()
    root=args.workspace.resolve();files,report=make(root)
    if args.write:
        require(not (root/OUT).exists(),'P05 output already exists')
        for path,raw in files.items():
            out=root/path;out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(raw)
    else:
        require({str(p.relative_to(root)) for p in (root/OUT).glob('*.json')}==set(files),'P05 output file set mismatch')
        for path,raw in files.items():require((root/path).read_bytes()==raw,'regeneration differs '+path)
    print(json.dumps({k:v for k,v in report.items() if k not in ('shards','related_files')},indent=2))
if __name__=='__main__':main()
