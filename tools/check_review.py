#!/usr/bin/env python3
"""Offline LGRP-002 structural/ledger verifier. Does not certify semantic review."""
import argparse
import hashlib
import json
import re
from collections import defaultdict
from pathlib import Path


def require(ok, message):
    if not ok:
        raise ValueError(message)


def load(root, name):
    path = (root / name).resolve()
    require(path.is_relative_to(root.resolve()), f'unsafe path {name}')
    return json.loads(path.read_text(encoding='utf-8'))


def fnv64(rows):
    h = 0xcbf29ce484222325
    for row in rows:
        for b in row.encode('utf-8'):
            h = ((h ^ b) * 0x100000001b3) & 0xffffffffffffffff
    return f'{h:016x}'


def fingerprint(packages):
    h = 0xcbf29ce484222325
    for p in packages:
        row = p['phase'] + '|' + p['kind'] + '|' + ','.join(
            f"{s['blob']}:{s['start']}:{s['end']}:{s['line_count']}" for s in p['slices']) + '\n'
        for b in row.encode('utf-8'):
            h = ((h ^ b) * 0x100000001b3) & 0xffffffffffffffff
    return f'{h:016x}'


def verify_plan(index, inventories, blobs, plan, packages):
    require(plan['version'] == 'LGRP-002', 'wrong plan version')
    refs = {r['key']: r for r in index['refs']}
    require(set(inventories) == set(refs), 'branch inventory missing')
    canonical = {}
    locations = set()
    for ref, entries in inventories.items():
        require(len(entries) == refs[ref]['entries'], f'{ref}: inventory count')
        require(sum(x['bytes'] for x in entries) == refs[ref]['bytes'], f'{ref}: byte count')
        require(fnv64(f"{x['path']}\t{x['blob']}\t{x['bytes']}\t{x['mode']}\n" for x in sorted(entries,key=lambda x:x['path'])) == refs[ref]['fingerprint'], f'{ref}: inventory fingerprint')
        paths = set()
        for x in entries:
            require(x['path'] not in paths, f'{ref}: duplicate path')
            paths.add(x['path'])
            require(bool(re.fullmatch('[0-9a-f]{40}', x['blob'])), 'invalid blob id')
            require(type(x['bytes']) is int and x['bytes'] >= 0, 'invalid size')
            old = canonical.setdefault(x['blob'], x['bytes'])
            require(old == x['bytes'], 'conflicting blob sizes')
            locations.add((ref, x['path'], x['mode'], x['blob']))
    require(len(locations) == index['branch_entries'], 'entry count mismatch')
    require(len(canonical) == index['unique_blobs'], 'blob count mismatch')
    require(sum(canonical.values()) == index['unique_bytes'], 'unique byte mismatch')
    require(len(blobs) == len(canonical), 'blob shard count')
    byblob = {}
    actual = set()
    for b in blobs:
        h = b['blob']
        require(h not in byblob and canonical.get(h) == b['bytes'], 'blob index mismatch')
        byblob[h] = b
        for loc in b['locations']:
            k = (loc['ref'], loc['path'], loc['mode'], h)
            require(k not in actual, 'duplicate alias')
            actual.add(k)
    require(actual == locations, 'alias set mismatch')
    ids = [p['id'] for p in packages]
    require(len(ids) == len(set(ids)) == plan['total_packages'], 'package id/count mismatch')
    require(ids == [f'R2-{n:04d}' for n in range(1, len(ids)+1)], 'package sequence')
    require(fingerprint(packages) == plan['ordered_fingerprint'], 'plan fingerprint mismatch')
    byphase = defaultdict(list)
    ranges = defaultdict(list)
    for p in packages:
        byphase[p['phase']].append(p)
        slices = p['slices']
        require(p['kind'] in ('READ', 'GATE', 'RECONCILE'), 'invalid package kind')
        require(p['planned_bytes'] == sum(s['end']-s['start'] for s in slices), 'package byte total')
        require(p['planned_lines'] == sum(s['line_count'] for s in slices), 'package line total')
        if p['kind'] != 'READ':
            require(not slices and p['planned_bytes'] == 0, 'gate has source slices')
            continue
        limit = plan['profiles'][p['profile']]
        require(0 < len(slices) <= limit['max_slices'], 'slice count exceeds profile')
        require(p['planned_bytes'] <= limit['max_bytes'], 'byte limit exceeded')
        for s in slices:
            h, a, z = s['blob'], s['start'], s['end']
            b = byblob.get(h)
            require(b is not None and b['bytes'] == s['blob_bytes'], 'unindexed blob/size')
            require(any(l['ref'] == s['ref'] and l['path'] == s['path'] for l in b['locations']), 'bad source locator')
            require(type(a) is int and type(z) is int and 0 <= a <= z <= b['bytes'], 'invalid interval')
            require(a < z or b['bytes'] == 0, 'empty nonempty-file interval')
            first,last,count=s['first_line'],s['last_line'],s['line_count']
            require(type(count) is int and count>0 and type(first) is int and type(last) is int and 0<first<=last and last-first+1==count, 'invalid planned line bounds')
            aliases=sorted({l['path'] for l in b['locations']} - {s['path']})
            require(s.get('alias_paths',[]) == (aliases if s['part']==s['parts'] else []), 'alias-path obligations mismatch')
            ranges[h].append((a, z, s['part'], s['parts'],first,last,count))
    require(set(ranges) == set(canonical), 'unassigned blob')
    for h, rr in ranges.items():
        rr.sort()
        require(rr[0][0] == 0 and rr[-1][1] == canonical[h], 'uncovered boundary')
        require(all(rr[k][0] == rr[k-1][1] for k in range(1,len(rr))), 'overlap or gap')
        require(all(r[2] == j+1 and r[3] == len(rr) for j,r in enumerate(rr)), 'part sequence')
        require(rr[0][4]==1 and all(rr[k][4] == rr[k-1][5]+1 for k in range(1,len(rr))), 'line overlap or gap')
    require(set(byphase) == {p['phase'] for p in plan['phases']}, 'phase mismatch')
    for ph in plan['phases']:
        pp = byphase[ph['phase']]
        require(len(pp) == ph['packages'] and pp[0]['id'] == ph['first'] and pp[-1]['id'] == ph['last'], 'phase boundaries')
        require(sum(p['planned_bytes'] for p in pp) == ph['planned_bytes'], 'phase bytes')
        require(sum(p['planned_lines'] for p in pp) == ph['planned_lines'], 'phase lines')
        require(len({s['blob'] for p in pp for s in p['slices']}) == ph['unique_blobs'], 'phase blobs')
        require(pp[-1]['kind'] == ('RECONCILE' if ph['phase']=='10' else 'GATE'), 'missing phase gate')
        require(all(p['kind']=='READ' for p in pp[:-1]), 'unexpected gate')
    require(sum(p['kind']=='READ' for p in packages)==plan['read_packages'], 'READ count')
    require(len(canonical)==plan['unique_blobs'] and sum(canonical.values())==plan['total_bytes'], 'plan/index totals')
    require(sum(p['planned_lines'] for p in packages)==plan['total_lines'], 'plan line total')
    require(plan['gate_packages']==sum(p['kind']!='READ' for p in packages), 'gate count')
    return byblob


def git_blob(data):
    return hashlib.sha1(b'blob '+str(len(data)).encode('ascii')+b'\0'+data).hexdigest()


def verify_ledger(index, plan, packages, ledgers, state, record_get=None):
    require(state['plan_version'] == plan['version'], 'state version mismatch')
    require(state['source_heads']=={r['branch']:r['commit'] for r in index['refs']}, 'state source heads mismatch')
    require(state['total_packages']==plan['total_packages'] and state['total_read_packages']==plan['read_packages'] and state['total_unique_blobs']==plan['unique_blobs'] and state['total_unique_bytes']==plan['total_bytes'] and state['total_lines']==plan['total_lines'], 'state denominators mismatch')
    require(set(ledgers) == {p['phase'] for p in plan['phases']}, 'ledger phase missing')
    all_entries = []
    for ph in plan['phases']:
        ledger = ledgers[ph['phase']]
        require(ledger['plan_version'] == plan['version'] and ledger['phase']==ph['phase'], 'ledger identity')
        phase_ids={p['id'] for p in packages if p['phase']==ph['phase']}
        require(all(e['package_id'] in phase_ids for e in ledger['entries']), 'ledger entry assigned to wrong phase')
        all_entries.extend(ledger['entries'])
    require(len(all_entries)<=len(packages), 'too many ledger rows')
    nbytes, nblobs, nread, nlines = 0, 0, 0, 0
    for entry,p in zip(all_entries,packages):
        require(entry['package_id']==p['id'] and entry['status']=='DONE', 'ledger not exact completed prefix')
        require(entry['bytes']==p['planned_bytes'] and entry['lines']==p['planned_lines'], 'ledger size mismatch')
        closed = sum(s['part']==s['parts'] for s in p['slices'])
        require(entry['completed_blobs']==closed, 'ledger blob credit mismatch')
        require(entry['kind']==p['kind'], 'ledger kind mismatch')
        record_path=f"review/records/LGRP-002/{p['id']}.json"
        note_path=f"review/records/LGRP-002/{p['id']}.md"
        require(entry['record']==record_path and entry['notes']==note_path, 'record path mismatch')
        require(all(re.fullmatch('[0-9a-f]{40}',entry[k]) for k in ('record_blob','notes_blob')), 'record blob ids missing')
        if record_get is not None:
            raw, raw_notes = record_get(record_path,note_path)
            require(git_blob(raw)==entry['record_blob'] and git_blob(raw_notes)==entry['notes_blob'], 'record content hash mismatch')
            r, notes=json.loads(raw),raw_notes.decode('utf-8')
            require(r['plan_version']==plan['version'] and r['package_id']==p['id'] and r['status']=='DONE', 'record not DONE')
            require(r['source_heads']==state['source_heads'], 'record source heads mismatch')
            require(bool(notes.strip()) and bool(r['claim_id']), 'missing review notes or claim')
            require(r['tests'] in ('NOT_RUN','AUTHORIZED_WITH_EVIDENCE'), 'invalid test status')
            require(len(r['slices'])==len(p['slices']), 'incomplete record slices')
            for got,want in zip(r['slices'],p['slices']):
                require(all(got[k]==want[k] for k in ('blob','ref','path','start','end','first_line','last_line','line_count')), 'wrong recorded slice')
                require(got['verified'] is True and got['read'] is True, 'unverified or unread slice')
                require(bool(got['summary'].strip()), 'missing semantic summary')
                first,last,count=got['first_line'],got['last_line'],got['line_count']
                require((count==0 and first is None and last is None) or (type(count) is int and type(first) is int and type(last) is int and 0<first<=last and last-first+1==count), 'invalid line interval')
                require(count>0 or want['blob_bytes']==0, 'nonempty slice has no lines')
                require(set(got.get('alias_notes',{}))==set(want.get('alias_paths',[])) and all(str(v).strip() for v in got.get('alias_notes',{}).values()), 'missing alias-role notes')
            if p['kind']!='READ':
                require(r.get('gate_checks_complete') is True and isinstance(r.get('open_items'),list), 'gate review incomplete')
        nbytes+=entry['bytes'];nlines+=entry['lines'];nblobs+=closed;nread+=p['kind']=='READ'
    n=len(all_entries)
    next_id=packages[n]['id'] if n<len(packages) else None
    require(state['completed_packages']==n and state['completed_read_packages']==nread and state['reviewed_bytes']==nbytes and state['read_completed_blobs']==nblobs and state['reviewed_lines']==nlines, 'state totals do not match ledger')
    require(state['next_package']==next_id, 'wrong next package')
    expected_shard=next((s['path'] for ph in plan['phases'] for s in ph['shards'] if next_id and s['first']<=next_id<=s['last']),None)
    require(state['next_plan_shard']==expected_shard, 'wrong next shard')
    require(state['last_completed']==(packages[n-1]['id'] if n else None), 'wrong last completed')
    status=state['status'];claim=state['claim']
    require(status in ('READY','IN_PROGRESS','PARTIAL','BLOCKED','COMPLETE'), 'unknown state')
    if next_id is None:
        require(status=='COMPLETE' and claim is None and state['active_package'] is None, 'not terminal')
    elif status=='IN_PROGRESS':
        require(state['active_package']==next_id and claim and claim['package_id']==next_id and all(claim.get(k) for k in ('id','owner','base_head','claimed_utc')), 'invalid active claim')
    else:
        require(status!='COMPLETE' and claim is None and state['active_package'] is None, 'unexpected active claim')
    cp=state['checkpoint']
    if status in ('PARTIAL','BLOCKED'):
        require(cp is not None and cp['package_id']==next_id and bool(cp['reason']), 'missing partial/blocked checkpoint')
    if cp is not None:
        require(cp['package_id']==next_id and 1<=cp['next_slice']<=len(packages[n]['slices'])+1, 'invalid checkpoint cursor')
        if cp.get('next_line') is not None:
            require(cp['next_slice']<=len(packages[n]['slices']), 'line cursor after final slice')
            s=packages[n]['slices'][cp['next_slice']-1]
            require(s['first_line']<=cp['next_line']<=s['last_line'], 'line cursor outside slice')
    return {'completed_packages':n,'completed_read_packages':nread,'reviewed_bytes':nbytes,'reviewed_lines':nlines,'read_completed_blobs':nblobs,'next_package':next_id}


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('workspace',type=Path)
    ap.add_argument('--with-records',action='store_true',help='Check every completed machine record and note file')
    args=ap.parse_args();root=args.workspace
    state=load(root,'review/STATE.json');plan=load(root,state['plan_index']);index=load(root,plan['source_index'])
    inventories={r['key']:[e for path in r['inventory'] for e in load(root,path)] for r in index['refs']}
    blobs=[b for path in index['blob_shards'] for b in load(root,path)]
    packages=[p for ph in plan['phases'] for shard in ph['shards'] for p in load(root,shard['path'])]
    verify_plan(index,inventories,blobs,plan,packages)
    ledgers={p['phase']:load(root,p['ledger']) for p in plan['phases']}
    get=(lambda r,n:((root/r).read_bytes(),(root/n).read_bytes())) if args.with_records else None
    result=verify_ledger(index,plan,packages,ledgers,state,get)
    print(json.dumps({'structural_status':'PASS','plan':plan['version'],'records_checked':args.with_records,'semantic_review_certified':False,'total_packages':len(packages),**result},indent=2))


if __name__=='__main__':
    main()
