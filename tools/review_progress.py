#!/usr/bin/env python3
"""P06: immutable ordered candidate, prefix accounting and evidence ledger.
Mechanical checks, never semantic certification or product execution."""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
from check_review import load, require
from plan_workload import digest, encoded
from plan_acceptance import validate_record, nonempty

OUT='review/execution-candidate'
KINDS=('READ','CROSS','ROLLUP','GATE','RECONCILE')
TERMINAL=('RESOLVED_SOURCE_SUPPORTED','CONTRADICTION_DOCUMENTED','MISSING_EVIDENCE_DOCUMENTED','OUT_OF_SCOPE_EXPLICIT')
OPEN='OPEN_REQUIRED_REVIEW'

def sha(raw):return hashlib.sha256(raw).hexdigest()
def git_blob(raw):return hashlib.sha1(b'blob '+str(len(raw)).encode()+b'\0'+raw).hexdigest()
def verified_file(root,item):
    raw=(root/item['path']).read_bytes()
    require(len(raw)==item['bytes'] and git_blob(raw)==item['blob'],'receipt mismatch '+item['path'])
    return raw
def shards(root,items):
    out=[]
    for item in items:
        raw=(root/item['path']).read_bytes()
        require(sha(raw)==item['sha256'],'shard hash mismatch '+item['path'])
        batch=json.loads(raw)
        require(len(batch)==item['count'],'shard length mismatch')
        out.extend(batch)
    return out

def candidate(root):
    receipt=load(root,'review/preparation/rounds/P05.json')
    for item in receipt['generated_files']:verified_file(root,item)
    a=load(root,'review/acceptance/INDEX.json')
    b=load(root,'review/plan-v3/INDEX.json')
    scope=load(root,'review/baseline/SCOPE.json')
    p=shards(root,[s for ph in b['phases'] for s in ph['shards']])
    u=shards(root,a['shards'])
    require(digest(p)==b['ordered_sha256']==a['base_plan_hash'],'source plan identity')
    require(digest(u)==a['ordered_sha256']==receipt['candidate']['ordered_sha256'],'acceptance order identity')
    by={x['id']:x for x in p};require(len(by)==len(p),'duplicate source package')
    order=load(root,'review/dependencies/ORDERING.json')
    require([x['id'] for x in u if x['id'] in by]==order['ordered_package_ids'],'P04 order not preserved')
    rows=[];known=set()
    for i,x in enumerate(u,1):
        require(x['ordinal']==i and x['id'] not in known and x['kind'] in KINDS,'unit identity')
        require(x['predecessor']==(rows[-1]['id'] if rows else None),'predecessor')
        require(len(x['inputs'])<=6 and len(set(x['inputs']))==len(x['inputs']) and set(x['inputs'])<=known,'dependency order')
        y=dict(x)
        if x['kind']=='READ':
            src=by[x['id']]
            require(src['kind']=='READ' and src['profile']==x['profile'] and src['planned_lines']==x['source_credit'] and src['planned_bytes']==x['source_bytes'],'source credit')
            require(set(src['continuation_dependencies'])<=known,'continuation order')
            y['source']=src
        else:require(x['source_credit']==0,'nonread source credit')
        rows.append(y);known.add(x['id'])
    require(len(rows)==a['total_units'] and Counter(x['kind'] for x in rows)==a['counts'],'unit totals')
    require({x['id'] for x in rows if x['kind']=='READ'}=={x['id'] for x in p if x['kind']=='READ'},'missing source assignment')
    ranges=defaultdict(list)
    for x in rows:
        for s in x.get('source',{}).get('slices',[]):ranges[s['blob']].append(s)
    for ss in ranges.values():
        off=0;line=1
        for i,s in enumerate(ss,1):
            require(s['start']==off and s['first_line']==line and s['part']==i and s['parts']==len(ss),'source interval sequence')
            off=s['end'];line=s['last_line']+1
        require(off==ss[0]['blob_bytes'],'source tail missing')
    totals=scope['totals']
    require(len(ranges)==totals['unique_blobs'] and sum(len(s) for s in ranges.values())==a['source_slices'],'blob/slice total')
    require(sum(x['source_credit'] for x in rows)==totals['unique_lf_lines'] and sum(x.get('source_bytes',0) for x in rows)==totals['unique_bytes'],'scope totals')
    delivery=load(root,'review/acceptance/DELIVERABLES.json')
    roots=a['topic_roots']
    require(len(roots)==22 and set(roots.values())<=known,'topic roots')
    legacy={x['id']:x['root_units'] for x in delivery['legacy_findings']}
    require(len(legacy)==13 and all(set(v)<=set(roots.values()) for v in legacy.values()),'legacy obligations')
    files={};index=[]
    for i in range(0,len(rows),16):
        batch=rows[i:i+16];path=f'{OUT}/units-{i//16+1:03d}.json'
        raw=encoded(batch);files[path]=raw
        index.append(dict(path=path,count=len(batch),first_ordinal=batch[0]['ordinal'],last_ordinal=batch[-1]['ordinal'],sha256=sha(raw)))
    schedule=dict(schema=1,version='LGRP-004-CANDIDATE',status='PROVISIONAL_PAUSED',baseline_id=scope['baseline_id'],baseline_commit=scope['baseline_commit'],acceptance_hash=a['ordered_sha256'],ordered_sha256=digest(rows),total_units=len(rows),counts=a['counts'],scope=dict(blobs=totals['unique_blobs'],bytes=totals['unique_bytes'],lines=totals['unique_lf_lines'],slices=a['source_slices']),topic_roots=roots,legacy=legacy,fact_classes=delivery['facts']['class'],shards=index,phase_rows=a['phase_rows'])
    files[f'{OUT}/INDEX.json']=encoded(schedule)
    forecast_rows=[forecast(schedule,rows,0,n) for n in (0,1,10,88,100,193,327,454,500,611,1000,1135,1303,1459,1757,1761)]
    files[f'{OUT}/FORECAST.json']=encoded(forecast_rows)
    return files,schedule,rows

def counters(schedule,rows,n):
    require(type(n) is int and 0<=n<=len(rows),'prefix out of bounds')
    done=rows[:n];cc=Counter(x['kind'] for x in done)
    ss=[s for x in done for s in x.get('source',{}).get('slices',[])]
    closed={x['id'] for x in done}
    return dict(completed_units=n,remaining_units=len(rows)-n,counts={k:cc[k] for k in KINDS},remaining_counts={k:schedule['counts'].get(k,0)-cc[k] for k in KINDS},source_lines=sum(s['line_count'] for s in ss),source_bytes=sum(s['end']-s['start'] for s in ss),source_slices=len(ss),completed_blobs=sum(s['part']==s['parts'] for s in ss),completed_topics=sum(x in closed for x in schedule['topic_roots'].values()),last_unit=done[-1]['id'] if done else None,next_unit=rows[n]['id'] if n<len(rows) else None,next_ordinal=n+1 if n<len(rows) else None,next_phase=rows[n]['phase'] if n<len(rows) else None)

def forecast(schedule,rows,completed,n):
    require(type(n) is int and n>=0,'N must be nonnegative integer')
    require(type(completed) is int and 0<=completed<=len(rows),'bad completed count')
    after=min(len(rows),completed+n)
    return dict(requested_successful_turns=n,usable_successful_turns=after-completed,excess_turns=max(0,completed+n-len(rows)),conditional=True,**counters(schedule,rows,after))

def locator_ok(loc,covered,schedule):
    require(isinstance(loc,dict) and loc.get('baseline_commit')==schedule['baseline_commit'],'wrong fact baseline')
    a,b=loc.get('line_start'),loc.get('line_end')
    require(type(a) is int and type(b) is int and 0<a<=b,'bad fact range')
    key=(loc.get('ref'),loc.get('path'),loc.get('blob'))
    rr=covered.get(key,[])
    cursor=a
    for first,last in sorted(rr):
        if last<cursor:continue
        if first>cursor:break
        cursor=last+1
        if cursor>b:return
    raise ValueError('locator outside completed/assigned source')

def id_digest(ids):
    return dict(count=len(ids),sha256=digest(sorted(ids)))

def verify_records(schedule,rows,entries,read_record,require_complete=False):
    """Rebuild all credit and issue state from exact append-only DONE prefix.
    read_record(unit_id) -> (raw JSON bytes, raw Markdown bytes).
    No cache, no hidden credit. Gate receipt calculated before adding gate."""
    require(len(entries)<=len(rows),'ledger overflow')
    positions={x['id']:x['ordinal'] for x in rows}
    known={};covered=defaultdict(list);facts={};questions={};findings={};legacy_seen=set();aggregates={};chain='0'*64
    for unit,entry in zip(rows,entries):
        uid=unit['id']
        require(entry.get('unit_id')==uid and entry.get('ordinal')==unit['ordinal'] and entry.get('status')=='DONE','not exact DONE prefix')
        raw,notes=read_record(uid)
        require(sha(raw)==entry.get('record_sha256') and sha(notes)==entry.get('notes_sha256'),'record/notes hash mismatch')
        require(nonempty(notes.decode('utf-8')),'empty full notes')
        r=json.loads(raw)
        require(r.get('schedule_sha256')==schedule['ordered_sha256'] and r.get('baseline_commit')==schedule['baseline_commit'],'record schedule/baseline mismatch')
        require(r.get('notes')==f'review/execution/records/{uid}.md','wrong notes path')
        validate_record(unit,r,unit.get('source'))
        require(r.get('input_record_hashes')==[dict(unit_id=i,record_sha256=known[i]) for i in unit['inputs']],'input hash lineage mismatch')
        for s in unit.get('source',{}).get('slices',[]):covered[(s['ref'],s['path'],s['blob'])].append((s['first_line'],s['last_line']))
        added=r.get('facts')
        require(isinstance(added,list),'missing facts')
        require(unit['kind']!='READ' or added or nonempty(r.get('no_new_facts_reason')),'READ facts or reason required')
        local_f=set();local_q=set();local_l=set()
        for i,f in enumerate(added,1):
            fid=f'FCT-{uid}-{i:03d}'
            require(f.get('fact_id')==fid and fid not in facts,'fact identity')
            require(f.get('class') in schedule['fact_classes'] and all(nonempty(f.get(k)) for k in ('subject_id','statement','authority_or_evidence_class','limitations')),'fact fields')
            require(isinstance(f.get('related_ids'),list),'related ids missing')
            locator_ok(f.get('source_locator'),covered,schedule)
            facts[fid]=f;local_f.add(fid)
        require(isinstance(r.get('fact_refs'),list) and isinstance(r.get('legacy_dispositions'),list),'missing fact_refs or legacy_dispositions')
        for fid in r['fact_refs']:
            require(fid in facts,'unknown fact reference');local_f.add(fid)
        for kind,store,ids,prefix in [('questions',questions,local_q,'Q'),('findings',findings,local_l,'LG')]:
            events=r.get(kind)
            require(isinstance(events,list),'missing issue events '+kind)
            new=0
            for e in events:
                id=e.get('id');op=e.get('op')
                require(nonempty(e.get('analysis')) and nonempty(e.get('severity')),'issue rationale/severity')
                locator_ok(e.get('source_locator'),covered,schedule)
                if op=='OPEN':
                    new+=1;require(id==f'{prefix}-{uid}-{new:03d}' and id not in store,'issue identity')
                    owner=e.get('owner_unit');require(owner in positions and positions[owner]>=unit['ordinal'],'issue owner absent or already passed')
                    require(e.get('status')==OPEN,'initial issue state')
                    store[id]=dict(owner=owner,status=OPEN)
                elif op=='DISPOSE':
                    require(id in store and store[id]['status']==OPEN and store[id]['owner']==uid,'invalid issue disposition owner/state')
                    require(e.get('status') in TERMINAL,'invalid disposition')
                    store[id]['status']=e['status']
                else:raise ValueError('unknown issue event')
                ids.add(id)
        for e in r['legacy_dispositions']:
            id=e.get('id')
            require(uid in schedule['legacy'].get(id,[]) and (id,uid) not in legacy_seen and e.get('status') in TERMINAL and nonempty(e.get('analysis')),'bad legacy disposition')
            locator_ok(e.get('source_locator'),covered,schedule)
            legacy_seen.add((id,uid));local_l.add(id)
        require({id for id,roots in schedule['legacy'].items() if uid in roots}=={id for id,u in legacy_seen if u==uid},'required legacy disposition missing')
        for id in r['question_ids']:
            require(id in questions,'unknown Q-ID');local_q.add(id)
        for id in r['finding_ids']:
            require(id in findings or id in schedule['legacy'],'unknown LG-ID');local_l.add(id)
        require(local_q==set(r['question_ids']) and local_l==set(r['finding_ids']),'issue events not indexed')
        cumulative=[set(local_f),set(local_q),set(local_l)]
        for i in unit['inputs']:
            for dst,src in zip(cumulative,aggregates[i]):dst.update(src)
        expected=dict(zip(('facts','questions','findings'),map(id_digest,cumulative)))
        require(r.get('cumulative_ids')==expected,'rollup identity loss or inflation')
        aggregates[uid]=cumulative
        require(not any(x['status']==OPEN and positions[x['owner']]<=unit['ordinal'] for st in (questions,findings) for x in st.values()),'required issue owner passed without disposition')
        if unit['kind'] in ('GATE','RECONCILE'):
            receipt=dict(prefix_count=unit['ordinal']-1,prefix_chain=chain,inputs=r['input_record_hashes'],cumulative_ids=expected,product_accepted=False)
            require(r.get('mechanical_receipt')==receipt,'gate receipt mismatch')
        if unit['kind']=='RECONCILE':
            require(legacy_seen=={(id,u) for id,rs in schedule['legacy'].items() for u in rs},'legacy dispositions incomplete')
            require(not any(x['status']==OPEN for st in (questions,findings) for x in st.values()),'required open review')
            require(set(facts)<=cumulative[0] and set(questions)<=cumulative[1] and set(findings)|set(schedule['legacy'])<=cumulative[2],'final aggregate missing IDs')
        known[uid]=entry['record_sha256']
        chain=digest(dict(previous=chain,unit_id=uid,record_sha256=entry['record_sha256'],notes_sha256=entry['notes_sha256']))
        require(entry.get('prefix_chain')==chain,'prefix chain mismatch')
    if require_complete:require(len(entries)==len(rows),'incomplete ledger')
    return dict(progress=counters(schedule,rows,len(entries)),prefix_chain=chain,facts=id_digest(facts),questions=id_digest(questions),findings=id_digest(set(findings)|set(schedule['legacy'])),open_required=sum(x['status']==OPEN for st in (questions,findings) for x in st.values()),legacy_dispositions=len(legacy_seen),semantic_certified=False)


def completion_fields(schedule,rows,entries,read_record,record):
    """Derive mechanical fields only, after the caller verified the prefix.
    The normal verifier independently recomputes and checks the result."""
    require(len(entries)<len(rows),'no next unit')
    unit=rows[len(entries)]
    require(record.get('unit_id')==unit['id'],'draft identity')
    aggregates={};hashes={}
    def sets(u,r):
        local=[{f['fact_id'] for f in r['facts']}|set(r['fact_refs']),set(r['question_ids']),set(r['finding_ids'])]
        for i in u['inputs']:
            for dst,src in zip(local,aggregates[i]):dst.update(src)
        return local
    for u,e in zip(rows,entries):
        raw,_=read_record(u['id'])
        require(sha(raw)==e['record_sha256'],'input changed during derivation')
        hashes[u['id']]=e['record_sha256']
        aggregates[u['id']]=sets(u,json.loads(raw))
    values=sets(unit,record)
    inputs=[dict(unit_id=i,record_sha256=hashes[i]) for i in unit['inputs']]
    cumulative=dict(zip(('facts','questions','findings'),map(id_digest,values)))
    fields=dict(input_record_hashes=inputs,cumulative_ids=cumulative)
    if unit['kind'] in ('GATE','RECONCILE'):
        fields['mechanical_receipt']=dict(prefix_count=len(entries),prefix_chain=entries[-1]['prefix_chain'] if entries else '0'*64,inputs=inputs,cumulative_ids=cumulative,product_accepted=False)
    return fields

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('workspace',type=Path);ap.add_argument('--write',action='store_true');ap.add_argument('--forecast',type=int);args=ap.parse_args()
    root=args.workspace.resolve();files,schedule,rows=candidate(root)
    if args.write:
        require(not (root/OUT).exists(),'candidate exists')
        for path,raw in files.items():
            out=root/path;out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(raw)
    else:
        require({str(p.relative_to(root)) for p in (root/OUT).glob('*.json')}==set(files),'candidate files mismatch')
        for path,raw in files.items():require((root/path).read_bytes()==raw,'regeneration mismatch '+path)
    zero=verify_records(schedule,rows,[],lambda _: (_ for _ in ()).throw(ValueError('unexpected record read')))
    print(json.dumps(dict(status='PASS',schedule_sha256=schedule['ordered_sha256'],total_units=len(rows),counts=schedule['counts'],scope=schedule['scope'],files=len(files),zero=zero,forecast=forecast(schedule,rows,0,args.forecast if args.forecast is not None else 100),source_executed=False),indent=2))
if __name__=='__main__':main()
