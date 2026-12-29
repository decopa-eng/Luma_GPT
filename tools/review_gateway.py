#!/usr/bin/env python3
"""Bounded read-only inspection of the exact candidate, not imported source execution."""
import argparse
import json
import subprocess
from pathlib import Path
from check_review import load,require
from review_progress import sha,verified_file,git_blob
from execution_status import snapshot,build_index
from read_review_slice import frozen_locator,read_frozen_blob,read_slice
from plan_workload import raw_lines
MAX_WIRE=18000
MAX_PAGE=4096
MAX_SOURCE=14000
def git(root,*args):
    return subprocess.check_output(['git','-C',str(root),*args])
def wire(obj,limit=MAX_WIRE):
    raw=(json.dumps(obj,ensure_ascii=False,separators=(',',':'))+'\n').encode('utf-8')
    require(len(raw)<=limit,'output budget exceeded; use a smaller page, no truncation')
    return raw
def source_binding(root):
    scope=load(root,'review/baseline/SCOPE.json')
    index=json.loads(verified_file(root,scope['source_index']))
    manifest=json.loads(verified_file(root,scope['manifest']))
    require(scope['baseline_commit']==manifest['import']['commit'],'baseline mismatch')
    for s in scope['snapshots']:
        path=s['frozen_prefix'].rstrip('/')
        for ref in ('HEAD',scope['baseline_commit']):
            require(git(root,'rev-parse',ref+':'+path).decode().strip()==s['tree'],'frozen subtree changed')
    return scope,index,manifest
def source_output(root,unit,binding):
    scope,index,manifest=binding
    require(unit['kind']=='READ','not a source unit')
    total=0;parts=[]
    for s in unit['source']['slices']:
        commit,path=frozen_locator(index,manifest,s)
        require(commit==scope['baseline_commit'],'wrong source commit')
        data=read_frozen_blob(root,index,manifest,s)
        first,last,chunk=read_slice(data,s)
        numbered=b''.join(str(n).encode()+b': '+line+(b'' if line.endswith(b'\n') else b'\n') for n,line in enumerate(raw_lines(chunk.encode()),first))
        total+=len(numbered)
        parts.append(dict(ref=s['ref'],path=path,commit=commit,blob=s['blob'],start=s['start'],end=s['end'],first_line=first,last_line=last,chunk_sha256=sha(chunk.encode()),text=chunk))
    require(total<=MAX_SOURCE,'source output budget exceeded')
    return wire(dict(unit_id=unit['id'],ordinal=unit['ordinal'],verified=True,semantic_credit=0,numbered_source_bytes=total,slices=parts))
def page(raw,offset,limit):
    require(type(offset) is int and type(limit) is int and 0<=offset<=len(raw) and 1<=limit<=MAX_PAGE,'page bounds')
    raw.decode('utf-8')
    require(offset==len(raw) or raw[offset]&0xc0!=0x80,'offset not UTF-8 boundary')
    end=min(len(raw),offset+limit)
    while end>offset and end<len(raw) and raw[end]&0xc0==0x80:end-=1
    require(end>offset or offset==len(raw),'page too small for codepoint')
    return dict(total_bytes=len(raw),sha256=sha(raw),offset=offset,end=end,next_offset=end if end<len(raw) else None,text=raw[offset:end].decode('utf-8'))
def context(unit,record,completed_ids):
    ids=unit['inputs'] if unit['kind']!='READ' else unit.get('continuation_dependencies',[])
    require(len(ids)<=6 and set(ids)<=completed_ids,'context not completed')
    capsules=[]
    for id in ids:
        raw,_=record(id);r=json.loads(raw)
        require(len(r['capsule'].encode())<=1000,'oversized capsule')
        capsules.append(dict(unit_id=id,record_sha256=sha(raw),capsule=r['capsule']))
    require(sum(len(c['capsule'].encode()) for c in capsules)<= (4096 if unit['kind']=='READ' else 6000),'context budget')
    return wire(dict(unit_id=unit['id'],inputs=capsules))
def obligations(unit,schedule,index):
    uid=unit['id'];result=[]
    for kind in ('questions','findings'):
        for id,events in sorted(index[kind].items()):
            if events[0].get('owner_unit')==uid and events[-1]['status']=='OPEN_REQUIRED_REVIEW':
                result.append(dict(kind=kind,id=id,events=events))
    for id,roots in sorted(schedule['legacy'].items()):
        if uid in roots and not any(e['unit_id']==uid for e in index['legacy_dispositions'].get(id,[])):
            result.append(dict(kind='legacy',id=id,source='docs/FINDINGS.md',required_root=uid))
    return result
def run(root,action,n=0,probe=False,record_id=None,part='json',offset=0,limit=MAX_PAGE):
    report,rows,record=snapshot(root,n)
    state=load(root,'review/execution/STATE.json')
    require(state['schedule_index']=='review/execution-candidate/INDEX.json','unexpected schedule path')
    count=report['verified']['progress']['completed_units'];ids={u['id'] for u in rows[:count]}
    if action=='status':return wire(report)
    if action=='audit-source':
        require(probe and state['execution_paused'],'audit-source only explicit preparation probe')
        binding=source_binding(root);sizes=[len(source_output(root,u,binding)) for u in rows if u['kind']=='READ']
        return wire(dict(status='PASS',read_units=len(sizes),max_wire_bytes=max(sizes),wire_cap=MAX_WIRE,source_cap=MAX_SOURCE,semantic_credit=0))
    if action=='record':
        require(record_id in ids and part in ('json','md'),'not a completed record')
        raw=record(record_id)[0 if part=='json' else 1]
        return wire(dict(unit_id=record_id,part=part,**page(raw,offset,limit)))
    require(count<len(rows),'complete')
    u=rows[count]
    require(not state['execution_paused'] or probe,'paused: explicit preparation probe required')
    if action=='next':
        return wire(dict(paused=state['execution_paused'],claim=state['claim'],checkpoint=state['checkpoint'],unit=u))
    if action=='source':return source_output(root,u,source_binding(root))
    if action=='context':return context(u,record,ids)
    if action=='obligations':
        schedule=load(root,state['schedule_index']);items=obligations(u,schedule,build_index(rows,record,count))
        raw=(json.dumps(items,ensure_ascii=False,separators=(',',':'))+'\n').encode()
        return wire(dict(unit_id=u['id'],due_count=len(items),**page(raw,offset,limit)))
    if action=='draft':
        cp=state['checkpoint'];require(cp is not None,'no checkpoint')
        raw=(root/cp['path']).read_bytes();require(sha(raw)==cp['sha256'],'draft mismatch')
        return wire(dict(unit_id=u['id'],**page(raw,offset,limit)))
    raise ValueError('unknown action')
def main():
    import sys
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('workspace',type=Path);p.add_argument('action',choices=('status','next','source','context','record','draft','obligations','audit-source'));p.add_argument('--forecast',type=int,default=0);p.add_argument('--preparation-probe',action='store_true');p.add_argument('--record-id');p.add_argument('--part',choices=('json','md'),default='json');p.add_argument('--offset',type=int,default=0);p.add_argument('--limit',type=int,default=MAX_PAGE);a=p.parse_args()
    sys.stdout.buffer.write(run(a.workspace.resolve(),a.action,a.forecast,a.preparation_probe,a.record_id,a.part,a.offset,a.limit))
if __name__=='__main__':main()
