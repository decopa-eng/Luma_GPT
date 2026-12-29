#!/usr/bin/env python3
"""P03 deterministic workload candidate. Never execute imported source."""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import re
import statistics
import subprocess
from check_review import load, require, verify_plan
from read_review_slice import read_frozen_blob, read_slice

VERSION='LGRP-003'
OUT='review/plan-v3'
PROFILES={
    'code':dict(max_bytes=8192,max_lines=100,max_points=180,max_output_bytes=10000,max_slices=3),
    'test':dict(max_bytes=8192,max_lines=100,max_points=190,max_output_bytes=10000,max_slices=3),
    'decision':dict(max_bytes=10000,max_lines=70,max_points=165,max_output_bytes=12000,max_slices=3),
    'history':dict(max_bytes=12288,max_lines=100,max_points=200,max_output_bytes=14000,max_slices=3),
    'data':dict(max_bytes=8192,max_lines=140,max_points=185,max_output_bytes=10000,max_slices=3),
}
FIELDS=('bytes','lines','points','output_bytes')
CONTROL=re.compile(r'\b(if|else|switch|case|while|for|return|throw|catch|assert|require|verify|reject|fail|except|raise)\b|&&|\|\|')
RISK=re.compile(r'\b(atomic|mutex|lease|epoch|callback|dma|signature|crc|rollback|auth|tls|overflow|timeout|quarantine|retire|malformed|power|consent|interlock)\b',re.I)
TEST=re.compile(r'\b(assert\w*|expect\w*|mutant|fixture|CHECK|REQUIRE|test_\w+)\b',re.I)
HEADING=re.compile(r'^\s{0,3}#{1,6}\s+\S')
DECL=re.compile(r'^(?:async\s+)?(?:def\b|class\b|struct\b|enum\b|namespace\b|template\b|function\b|TEST(?:_F)?\s*\()')
CLOSE=re.compile(r'^\s*}\s*;?\s*(?://.*)?$')
def profile(path,phase):
    p=path.lower()
    if p.endswith(('.json','.csv','.jsonl')): return 'data'
    if p.endswith(('.md','.rst','.txt')) and not p.endswith('cmakelists.txt'):
        return 'history' if phase in ('07','08','09') and ('/research/' in p or '/validation/' in p or p.endswith('/progress.md')) else 'decision'
    if '/tests/' in p or p.startswith(('tests/','simulator/')): return 'test'
    return 'code'
def raw_lines(data):
    parts=data.split(b'\n')
    return [p+b'\n' for p in parts[:-1]]+([parts[-1]] if parts[-1] else [])
def zero(): return dict.fromkeys(FIELDS,0)
def add(a,b): return {k:a[k]+b[k] for k in FIELDS}
def fits(m,kind,n):
    lim=PROFILES[kind]
    return n<=lim['max_slices'] and all(m[k]<=lim['max_'+k] for k in FIELDS)
def line_metrics(raw,n,kind):
    t=raw.decode('utf-8')
    score=1+min(4,(max(0,len(raw)-81)+119)//120)
    if kind in ('code','test'):
        score+=min(4,len(CONTROL.findall(t)))+int(bool(RISK.search(t)))+int(kind=='test' and bool(TEST.search(t)))
    elif kind in ('decision','history'):
        score+=int(bool(RISK.search(t)))+int(t.count('|')>3)
    return dict(bytes=len(raw),lines=1,points=score,output_bytes=len(str(n))+2+len(raw)+int(not raw.endswith(b'\n')))
def boundary(lines,i,kind,fence):
    if i==len(lines): return (5,'FILE_END')
    prev=lines[i-1].decode('utf-8').rstrip('\r\n')
    nxt=lines[i].decode('utf-8').rstrip('\r\n')
    if kind in ('decision','history'):
        if fence[i]: return (0,'FENCE_CONTINUATION')
        if HEADING.match(nxt): return (4,'BEFORE_HEADING')
    elif kind=='data':
        if prev.rstrip().endswith(('},','],')): return (3,'DATA_ENTRY_HINT')
    else:
        if DECL.match(nxt): return (4,'DECLARATION_HINT')
        if CLOSE.match(prev): return (3,'CLOSING_BRACE_HINT')
    if not prev.strip(): return (2,'BLANK')
    return (0,'EXACT_LINE_CONTINUATION')
def split_blob(data,loc,kind,aliases):
    lines=raw_lines(data)
    require(lines,'empty source needs explicit policy')
    offsets=[0]; metrics=[]; fence=[False]
    for n,line in enumerate(lines,1):
        offsets.append(offsets[-1]+len(line))
        metrics.append(line_metrics(line,n,kind))
        t=line.decode('utf-8').lstrip()
        fence.append(not fence[-1] if kind in ('decision','history') and t.startswith((chr(96)*3,'~~~')) else fence[-1])
    parts=[]; start=0
    while start<len(lines):
        used=zero(); choices=[];end=start
        while end<len(lines):
            proposed=add(used,metrics[end])
            if not fits(proposed,kind,1): break
            end+=1;used=proposed
            rank,label=boundary(lines,end,kind,fence)
            choices.append((end,used,rank,label))
        require(choices,'single line exceeds budget: '+loc['path']+':'+str(start+1))
        best=choices[-1]
        if end<len(lines):
            lower=start+max(1,((end-start)*65+99)//100)
            pool=[c for c in choices if c[0]>=lower and c[2]>0]
            if pool: best=max(pool,key=lambda c:(c[2],c[0]))
        stop,m,_,label=best
        parts.append(dict(blob=loc['blob'],ref=loc['ref'],path=loc['path'],start=offsets[start],end=offsets[stop],blob_bytes=len(data),first_line=start+1,last_line=stop,line_count=stop-start,workload=m,end_boundary=label,continuation=start!=0))
        start=stop
    for i,s in enumerate(parts,1): s.update(part=i,parts=len(parts),alias_paths=aliases if i==len(parts) else [])
    return parts
def digest(obj):
    return hashlib.sha256(json.dumps(obj,ensure_ascii=False,sort_keys=True,separators=(',',':')).encode('utf-8')).hexdigest()
def encoded(obj): return (json.dumps(obj,ensure_ascii=False,indent=2)+'\n').encode('utf-8')
def inputs(root):
    scope=load(root,'review/baseline/SCOPE.json')
    require(scope['status']=='FROZEN_SOURCE_SCOPE_VERIFIED','unverified scope')
    for item in [scope['source_index'],scope['manifest'],*scope['index_shards'],scope['verified_provisional_plan']['index']]:
        raw=(root/item['path']).read_bytes()
        h=hashlib.sha1(b'blob '+str(len(raw)).encode()+b'\0'+raw).hexdigest()
        require(h==item['blob'] and len(raw)==item['bytes'],'P02 receipt mismatch: '+item['path'])
    index=load(root,scope['source_index']['path'])
    manifest=load(root,scope['manifest']['path'])
    old=load(root,scope['verified_provisional_plan']['index']['path'])
    inventories={r['key']:[e for f in r['inventory'] for e in load(root,f)] for r in index['refs']}
    blobs=[b for f in index['blob_shards'] for b in load(root,f)]
    old_packages=[p for ph in old['phases'] for sh in ph['shards'] for p in load(root,sh['path'])]
    byblob=verify_plan(index,inventories,blobs,old,old_packages)
    for snap in manifest['snapshots']:
        got=subprocess.check_output(['git','-C',str(root),'rev-parse','HEAD:'+snap['destination']],text=True).strip()
        require(got==snap['tree_sha1'],'frozen tree changed')
    return scope,index,manifest,old,old_packages,byblob
def build(root):
    scope,index,manifest,old,old_packages,byblob=inputs(root)
    owners={}; ordered=defaultdict(list)
    for p in old_packages:
        for s in p['slices']:
            h=s['blob']
            if h not in owners:
                owners[h]=(p['phase'],p['group'],s);ordered[p['phase']].append(h)
            else:
                ph,g,f=owners[h]
                require((ph,g,f['ref'],f['path'])==(p['phase'],p['group'],s['ref'],s['path']),'old ownership mismatch')
    require(set(owners)==set(byblob),'old coverage incomplete')
    files={};packages=[];phases=[];data_by_blob={};blob_metrics=[];last={}
    def assign(p):
        p['id']=f'R3-{len(packages)+1:04d}'
        p['predecessor']=packages[-1]['id'] if packages else None
        packages.append(p)
        return p
    for ph in old['phases']:
        phase=ph['phase'];rows=[];cur=None
        def flush():
            nonlocal cur
            if cur is None: return
            cur['continuation_dependencies']=sorted({last[s['blob']] for s in cur['slices'] if s['part']>1})
            p=assign(cur)
            for s in p['slices']: last[s['blob']]=p['id']
            rows.append(p);cur=None
        for h in ordered[phase]:
            _,group,loc=owners[h]
            aliases=sorted({l['path'] for l in byblob[h]['locations']}-{loc['path']})
            kind=profile(loc['path'],phase)
            data=read_frozen_blob(root,index,manifest,loc);data_by_blob[h]=data
            parts=split_blob(data,loc,kind,aliases)
            blob_metrics.append(dict(blob=h,phase=phase,profile=kind,ref=loc['ref'],path=loc['path'],bytes=len(data),lines=sum(s['line_count'] for s in parts),slices=len(parts),points=sum(s['workload']['points'] for s in parts)))
            for s in parts:
                m=s['workload']
                if cur is not None and (cur['group']!=group or cur['profile']!=kind or s['parts']>1 or any(x['parts']>1 for x in cur['slices']) or not fits(add(cur['workload'],m),kind,len(cur['slices'])+1)): flush()
                if cur is None: cur=dict(phase=phase,group=group,profile=kind,kind='READ',workload=zero(),slices=[],planned_bytes=0,planned_lines=0)
                cur['slices'].append(s);cur['workload']=add(cur['workload'],m)
                cur['planned_bytes']=cur['workload']['bytes'];cur['planned_lines']=cur['workload']['lines']
                if s['parts']>1: flush()
        flush()
        old_gate=next(p for p in old_packages if p['phase']==phase and p['kind']!='READ')
        gate=assign(dict(phase=phase,group='phase-gate',profile='gate',kind=old_gate['kind'],planned_bytes=0,planned_lines=0,workload=zero(),slices=[],continuation_dependencies=[],input_read_packages=len(rows),checks=[
            'Exact coverage, ordered completion ledger and record hashes.',
            *[x for x in old_gate['checks'] if '769 ranges' not in x],
            'Use incremental bounded rollups; no source reread. P05/P06 must define output and rollup contracts before P10 freeze.']))
        rows.append(gate)
        shards=[]
        for i in range(0,len(rows),10):
            batch=rows[i:i+10];path=f"{OUT}/{batch[0]['id']}-{batch[-1]['id']}.json"
            raw=encoded(batch);files[path]=raw
            shards.append(dict(path=path,first=batch[0]['id'],last=batch[-1]['id'],count=len(batch),sha256=hashlib.sha256(raw).hexdigest()))
        phases.append(dict(phase=phase,title=ph['title'],first=rows[0]['id'],last=rows[-1]['id'],packages=len(rows),read_packages=len(rows)-1,planned_bytes=sum(p['planned_bytes'] for p in rows),planned_lines=sum(p['planned_lines'] for p in rows),unique_blobs=len({s['blob'] for p in rows for s in p['slices']}),shards=shards))
    reads=[p for p in packages if p['kind']=='READ'];old_reads=[p for p in old_packages if p['kind']=='READ']
    def stats(key):
        vals=sorted(p['workload'][key] for p in reads)
        return dict(min=vals[0],median=statistics.median(vals),p90=vals[(len(vals)*90+99)//100-1],max=vals[-1])
    plan=dict(schema=3,version=VERSION,status='PROVISIONAL_PAUSED',supersedes_candidate=old['version'],baseline_id=scope['baseline_id'],baseline_commit=scope['baseline_commit'],source_index=scope['source_index']['path'],source_scope='review/baseline/SCOPE.json',total_packages=len(packages),read_packages=len(reads),gate_packages=len(packages)-len(reads),unique_blobs=len(byblob),total_bytes=sum(p['planned_bytes'] for p in reads),total_lines=sum(p['planned_lines'] for p in reads),total_slices=sum(len(p['slices']) for p in reads),profiles=PROFILES,phases=phases,ordered_sha256=digest(packages),work_budget=dict(source_numbered_output_max_bytes=14000,previous_slice_context_max_bytes=4096,additional_reference_max_count=2,additional_reference_total_bytes=4096,notes_target_bytes=6000,explanation='Conservative byte/line/lexical complexity budgets, not a model token or time guarantee. Unexpected complexity/access: checkpoint PARTIAL/BLOCKED without credit. Boundary hints are not parser guarantees.'),measured=dict(old_read_packages=len(old_reads),old_max_lines=max(p['planned_lines'] for p in old_reads),old_max_bytes=max(p['planned_bytes'] for p in old_reads),read_workload={k:stats(k) for k in FIELDS},boundary_counts=dict(sorted(Counter(s['end_boundary'] for p in reads for s in p['slices']).items()))))
    verify_candidate(plan,packages,byblob,data_by_blob,scope)
    files[f'{OUT}/INDEX.json']=encoded(plan);files[f'{OUT}/WORKLOAD.json']=encoded(blob_metrics)
    return files,plan,packages

def verify_candidate(plan,packages,byblob,data_by_blob,scope):
    require(plan['version']==VERSION and plan['status']=='PROVISIONAL_PAUSED','bad candidate')
    require(plan['ordered_sha256']==digest(packages),'ordered hash mismatch')
    require(len(packages)==plan['total_packages'],'wrong package count')
    require([p['id'] for p in packages]==[f'R3-{i:04d}' for i in range(1,len(packages)+1)],'sequence mismatch')
    ranges=defaultdict(list);phase_rows=defaultdict(list);previous=None;last={}
    for p in packages:
        require(p['predecessor']==previous,'bad predecessor')
        phase_rows[p['phase']].append(p)
        if p['kind']=='READ':
            require(p['slices'] and fits(p['workload'],p['profile'],len(p['slices'])),'empty or oversized package')
            total=zero();deps=set()
            for s in p['slices']:
                h=s['blob'];b=byblob[h];data=data_by_blob[h]
                require(p['profile']==profile(s['path'],p['phase']),'wrong profile')
                require(any(l['ref']==s['ref'] and l['path']==s['path'] for l in b['locations']),'wrong alias')
                first,end,chunk=read_slice(data,s);actual=zero()
                for n,line in enumerate(raw_lines(chunk.encode('utf-8')),first): actual=add(actual,line_metrics(line,n,p['profile']))
                require(actual==s['workload'],'slice workload mismatch')
                require(s['alias_paths']==(sorted({l['path'] for l in b['locations']}-{s['path']}) if s['part']==s['parts'] else []),'alias obligation mismatch')
                require(s['continuation']==(s['start']>0),'continuation mismatch')
                if s['part']>1:
                    require(h in last,'missing prior slice');deps.add(last[h])
                ranges[h].append(s);total=add(total,actual)
            require(sorted(deps)==p['continuation_dependencies'],'dependency mismatch')
            require(total==p['workload'] and p['planned_bytes']==total['bytes'] and p['planned_lines']==total['lines'],'package totals mismatch')
            for s in p['slices']: last[s['blob']]=p['id']
        else:
            require(p['kind'] in ('GATE','RECONCILE') and not p['slices'] and p['planned_bytes']==p['planned_lines']==0 and p['workload']==zero(),'invalid gate')
        previous=p['id']
    require(set(ranges)==set(byblob),'unassigned blob')
    for h,ss in ranges.items():
        offset=0;line=1
        for i,s in enumerate(ss,1):
            require(s['start']==offset and s['first_line']==line and s['part']==i and s['parts']==len(ss),'gap overlap or wrong ordinal')
            offset=s['end'];line=s['last_line']+1
        require(offset==len(data_by_blob[h]) and line-1==len(raw_lines(data_by_blob[h])),'uncovered bytes or lines')
    for ph in plan['phases']:
        rows=phase_rows[ph['phase']]
        require(len(rows)==ph['packages'] and rows[0]['id']==ph['first'] and rows[-1]['id']==ph['last'],'phase mismatch')
        require(rows[-1]['kind']==('RECONCILE' if ph['phase']=='10' else 'GATE') and all(p['kind']=='READ' for p in rows[:-1]),'gate ordering')
        require(rows[-1]['input_read_packages']==ph['read_packages']==len(rows)-1,'gate input count')
        require(sum(p['planned_bytes'] for p in rows)==ph['planned_bytes'] and sum(p['planned_lines'] for p in rows)==ph['planned_lines'],'phase totals')
        require(len({s['blob'] for p in rows for s in p['slices']})==ph['unique_blobs'],'phase blobs')
    totals=scope['totals']
    require(plan['unique_blobs']==len(ranges)==totals['unique_blobs'],'blob count')
    require(plan['total_bytes']==sum(p['planned_bytes'] for p in packages)==totals['unique_bytes'],'byte count')
    require(plan['total_lines']==sum(p['planned_lines'] for p in packages)==totals['unique_lf_lines'],'line count')
    require(plan['total_slices']==sum(len(v) for v in ranges.values()),'slice count')
    require(plan['read_packages']==sum(p['kind']=='READ' for p in packages) and plan['gate_packages']==sum(p['kind']!='READ' for p in packages)==10,'kind count')
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('workspace',type=Path);ap.add_argument('--write',action='store_true');args=ap.parse_args()
    root=args.workspace.resolve();files,plan,packages=build(root)
    if args.write:
        require(not (root/OUT).exists(),'candidate exists; verify instead')
        for path,raw in files.items():
            out=root/path;out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(raw)
    else:
        require({str(p.relative_to(root)) for p in (root/OUT).glob('*.json')}==set(files),'candidate file set mismatch')
        for path,raw in files.items(): require((root/path).read_bytes()==raw,'candidate regeneration differs: '+path)
    print(json.dumps(dict(status='PASS',candidate=plan['version'],total_packages=plan['total_packages'],read_packages=plan['read_packages'],gate_packages=plan['gate_packages'],total_slices=plan['total_slices'],unique_blobs=plan['unique_blobs'],bytes=plan['total_bytes'],lines=plan['total_lines'],ordered_sha256=plan['ordered_sha256'],measured=plan['measured'],phases=[{k:p[k] for k in ('phase','first','last','packages','read_packages','planned_lines','planned_bytes','unique_blobs')} for p in plan['phases']],first=packages[0],source_executed=False,semantic_credit=0),indent=2))
if __name__=='__main__': main()
