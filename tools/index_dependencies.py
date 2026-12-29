#!/usr/bin/env python3
"""P04 source-grounded navigation, authority and dependency index; no imported code execution."""
import argparse
from bisect import bisect_left
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path, PurePosixPath
import posixpath
import re
import subprocess
from urllib.parse import unquote, urlsplit
from check_review import load, require
from plan_workload import digest, encoded, raw_lines

OUT='review/dependencies'
INCLUDE=re.compile(r'^\s*#\s*include\s*([<"])([^>"\n]+)[>"]')
LINK=re.compile(r'!?\[[^\]\n]+\]\(([^)\s]+)(?:\s+"[^"]*")?\)')
ADR=re.compile(r'\bADR\s*[- ]?\s*(\d{4})(?!\d)(?:(?:\s*[/–-]\s*)(\d{4})(?!\d))*',re.I)
EV=re.compile(r'\bEV-(?:HOST|ESP32|PLAN|REF)-[0-9]+[A-Z]*\b')
WP=re.compile(r'\bWP(?:0[1-9]|1[0-6])(?:\.\d{2})?\b')
SOURCE_EXT={'.h','.hpp','.hh','.c','.cc','.cpp','.cxx','.inc'}
AUTH={
 'AGENTS.md':'OWNER_WORKING_RULES',
 'docs/architecture/DECISION_AUTHORITY.md':'PRECEDENCE',
 'docs/architecture/ARCHITECTURE_CONSTITUTION.md':'CONSTITUTION',
 'docs/adr/0001-lma2-modular-architecture-ha-p0.md':'APPROVED_DESIGN',
 'docs/adr/0002-cpp20-native-esp-idf.md':'APPROVED_LANGUAGE',
 'docs/adr/0003-sdk6-toolchain-qualification.md':'PREFERRED_CANDIDATE',
 'docs/adr/0006-focused-development-execution.md':'APPROVED_EXECUTION_ONLY',
 'docs/adr/0080-corrected-two-esp32-reference-boards.md':'APPROVED_HARDWARE_CORRECTION',
 'docs/research/DUAL_PLATFORM_BASELINE.md':'ACTIVE_BOARD_SCOPE',
 'docs/research/FEATURE_DECISIONS.md':'FEATURE_SCOPE',
 'docs/research/ACCEPTANCE_CRITERIA.md':'ACCEPTANCE_GATES',
 'docs/research/DUAL_RESOURCE_BUDGET.md':'UNMEASURED_RESOURCE_TARGETS',
 'docs/planning/work-packages.json':'STATIC_TASK_DEPENDENCIES',
 'docs/planning/PROGRESS.md':'TASK_STATUS',
 'docs/planning/BLOCKERS.md':'BLOCKER_STATUS',
 'docs/research/RISK_REGISTER.md':'RISK_STATUS',
 'docs/validation/EVIDENCE_INDEX.md':'EVIDENCE_AUTHORITY',
}
def role(ref,p):
    if ref!='dev': return 'ALTERNATE_SNAPSHOT_CONTEXT'
    if p in AUTH:return AUTH[p]
    if p.startswith('docs/adr/'):return 'IMPLEMENTATION_CANDIDATE_ADR'
    if p.startswith('docs/research/archive/') or re.search(r'(?:^|/)\d{2}-',p):return 'HISTORICAL_RESEARCH'
    if p.startswith('docs/validation/') or p.endswith('_RESULTS.md'):return 'EVIDENCE_RECORD_NOT_NEW_TEST'
    if p.startswith('docs/architecture/'):return 'CONTRACT_OR_DESIGN_REVIEW'
    if p.startswith('docs/planning/'):return 'PLAN_OR_PROVENANCE'
    if '/tests/' in p or p.startswith(('tests/','simulator/')):return 'TEST_OR_HOST_MODEL'
    if p.startswith('firmware/'):return 'IMPLEMENTATION_NOT_PRODUCT_PROOF'
    if p.startswith(('tools/','.github/','qualification/')):return 'TOOL_OR_QUALIFICATION'
    return 'CONTEXT_REVIEW'
def include_targets(p,name,style,paths):
    # Resolve only exact local relative path or known include-root suffix.
    relative=posixpath.normpath(posixpath.join(posixpath.dirname(p),name))
    if style=='"' and relative in paths:return [relative],'RELATIVE'
    candidates=sorted(q for q in paths if q.endswith('/include/'+name) or q=='include/'+name)
    if candidates:return candidates,'INCLUDE_ROOT_HINT'
    if style=='"':
        candidates=sorted(q for q in paths if PurePosixPath(q).name==name)
        if candidates:return candidates,'BASENAME_HINT_NOT_COMPILER_PROOF'
    return [],'EXTERNAL_OR_UNRESOLVED'
def link_target(p,url,paths):
    u=urlsplit(url)
    if u.scheme or u.netloc or not u.path or u.path.startswith('/'):return None
    dest=posixpath.normpath(posixpath.join(posixpath.dirname(p),unquote(u.path)))
    if dest in paths:return dest
    if dest.rstrip('/')+'/README.md' in paths:return dest.rstrip('/')+'/README.md'
    if any(q.startswith(dest.rstrip('/')+'/') for q in paths):return None # directory navigation
    return ''
def module(p):
    if p.startswith('firmware/components/'):return p.split('/')[2]
    if p.startswith('firmware/main/'):return 'app'
    return None
def dag(graph):
    seen=set();active=set()
    def visit(n):
        require(n in graph,'unknown graph node '+n)
        require(n not in active,'cycle in declared graph')
        if n in seen:return
        active.add(n)
        for d in graph[n]:visit(d)
        active.remove(n);seen.add(n)
    for n in graph:visit(n)
def make(root):
    scope=load(root,'review/baseline/SCOPE.json')
    index=load(root,scope['source_index']['path'])
    plan=load(root,'review/plan-v3/INDEX.json')
    p03=load(root,'review/preparation/rounds/P03.json')
    require(p03['candidate']['ordered_sha256']==plan['ordered_sha256'],'P03 plan identity mismatch')
    packages=[]
    for ph in plan['phases']:
        for sh in ph['shards']:
            raw=(root/sh['path']).read_bytes()
            require(hashlib.sha256(raw).hexdigest()==sh['sha256'],'candidate shard changed')
            packages.extend(json.loads(raw))
    require(digest(packages)==plan['ordered_sha256'],'ordered plan mismatch')
    require(len(packages)==plan['total_packages'],'package count mismatch')
    ranges=defaultdict(list)
    for p in packages:
        for s in p['slices']:ranges[s['blob']].append((s['first_line'],s['last_line'],p['id']))
    for r in ranges.values():r.sort()
    byref={}; refs={r['key']:r for r in index['refs']}; data={}
    for r in index['refs']:
        entries=[e for path in r['inventory'] for e in load(root,path)]
        byref[r['key']]={e['path']:e for e in entries}
        require(len(byref[r['key']])==r['entries'],'inventory duplicate')
    def git(*args):return subprocess.check_output(['git','-C',str(root),*args])
    for snap in scope['snapshots']:
        require(git('rev-parse','HEAD:'+snap['frozen_prefix'].rstrip('/')).decode().strip()==snap['tree'],'frozen subtree changed')
        require(git('rev-parse',scope['baseline_commit']+':'+snap['frozen_prefix'].rstrip('/')).decode().strip()==snap['tree'],'import subtree changed')
    for paths in byref.values():
        for e in paths.values():
            h=e['blob']
            if h in data:continue
            raw=git('cat-file','blob',h)
            require(len(raw)==e['bytes'] and hashlib.sha1(b'blob '+str(len(raw)).encode()+b'\0'+raw).hexdigest()==h,'source hash mismatch')
            data[h]=raw_lines(raw)
            require(h in ranges and ranges[h][0][0]==1 and ranges[h][-1][1]==len(data[h]),'source not planned')
    def package_at(h,line):
        rr=ranges[h];i=bisect_left([x[1] for x in rr],line)
        require(i<len(rr) and rr[i][0]<=line<=rr[i][1],'unassigned source line')
        return rr[i][2]
    def anchor(ref,p):
        e=byref[ref][p];rr=ranges[e['blob']]
        return dict(ref=ref,path=p,blob=e['blob'],first_package=rr[0][2],last_package=rr[-1][2],role=role(ref,p))
    def source_text(p):return b''.join(data[byref['dev'][p]['blob']]).decode()
    declared=json.loads(source_text('docs/architecture/dependency-policy.json'))
    graph=declared['dependencies'];dag(graph)
    wp=json.loads(source_text('docs/planning/work-packages.json'))
    wp_graph={p['id']:p['depends_on'] for p in wp['packages']};dag(wp_graph)
    tasks={t['id'] for p in wp['packages'] for t in p['tasks']}
    require(len(tasks)==225 and len(wp_graph)==16,'unexpected task inventory')
    all_nodes=[];counts=Counter();timing=Counter();unresolved=Counter();include_pairs=Counter()
    package_counts=defaultdict(Counter);adr_rows=[]
    for ref,paths in byref.items():
        adr_paths={int(PurePosixPath(p).name[:4]):p for p in paths if re.match(r'^docs/adr/\d{4}-',p)}
        for p,e in sorted(paths.items()):
            h=e['blob']; a=anchor(ref,p);edges=defaultdict(list);ext=PurePosixPath(p).suffix.lower()
            def edge(kind,token,line,targets,resolution):
                edges[(kind,token,tuple(targets),resolution)].append(line)
            if ref=='dev' and p in adr_paths.values():
                adr_rows.append(dict(id=next(n for n,q in adr_paths.items() if q==p),title=data[h][0].decode().strip(),**a))
            for n,raw in enumerate(data[h],1):
                line=raw.decode('utf-8')
                if ext in SOURCE_EXT:
                    inc=INCLUDE.match(line)
                    if inc:
                        style,name=inc.groups();ts,how=include_targets(p,name,style,paths)
                        edge('INCLUDE',name,n,ts,how)
                        if ref=='dev' and len(ts)==1 and module(p) and module(ts[0]) and module(p)!=module(ts[0]):
                            include_pairs[(module(p),module(ts[0]))]+=1
                if ext=='.md':
                    for link in LINK.finditer(line):
                        token=link.group(1);dest=link_target(p,token,paths)
                        if dest is not None:edge('DOC_LINK',token,n,[dest] if dest else [],'RELATIVE_LINK' if dest else 'UNRESOLVED_RELATIVE')
                    for m in ADR.finditer(line):
                        # Extract explicit numeric tokens only; ranges not expanded or inferred.
                        for num in re.findall(r'\d{4}',m.group()):
                            dest=adr_paths.get(int(num))
                            if dest and dest!=p:edge('ADR_MENTION',num,n,[dest],'TEXT_REFERENCE_NOT_SUPERSESSION')
                # IDs indexed in all text; a mention is not evidence or ownership proof.
                for ev in set(EV.findall(line)):edge('EVIDENCE_ID',ev,n,[],'ID_MENTION')
                for w in set(WP.findall(line)):edge('WORK_ID',w,n,[],'ID_MENTION')
            out=[]
            for (kind,token,targets,how),ns in sorted(edges.items()):
                ns=sorted(set(ns));source_pkgs=sorted({package_at(h,n) for n in ns})
                targets=[anchor(ref,q) for q in targets]
                schedule=[]
                for target in targets:
                    # Defer cross-read confirmation until both source and target covered.
                    settle=max(source_pkgs[-1],target['last_package'])
                    schedule.append({'target_blob':target['blob'],'eligible_after':settle,'target_last_package':target['last_package']})
                    for sp in source_pkgs:timing['FORWARD' if target['last_package']>sp else 'ALREADY_SCHEDULED']+=1
                counts[kind]+=len(ns)
                if not targets and how not in ('ID_MENTION',):unresolved[how]+=len(ns)
                for sp in source_pkgs:package_counts[sp][kind]+=1
                out.append(dict(kind=kind,token=token,lines=ns,source_packages=source_pkgs,resolution=how,targets=targets,eligible_checks=schedule))
            if ref!='dev' and p in byref['dev']:
                target=anchor('dev',p)
                relation='SAME_BLOB_DIFFERENT_CONTEXT' if target['blob']==h else 'DIFFERENT_BLOB_SAME_PATH'
                a['dev_comparison']={'relation':relation,'target':target,'eligible_after':max(a['last_package'],target['last_package'])}
                counts[relation]+=1
            a['edges']=out;all_nodes.append(a)
    require(len(all_nodes)==scope['totals']['path_versions'],'path-version coverage mismatch')
    require(len(adr_rows)==80,'ADR inventory mismatch')
    impl=sorted({module(p) for p in byref['dev'] if p.startswith('firmware/components/')})
    cmake={}
    for mod in impl:
        p=f'firmware/components/{mod}/CMakeLists.txt'
        line=source_text(p)
        m=re.search(r'\bREQUIRES\s+([^)]*)\)',line)
        cmake[mod]=sorted(m.group(1).split()) if m else []
    policy_checks=[{'module':m,'declared':sorted(graph[m]),'cmake_requires':cmake[m],'match':sorted(graph[m])==cmake[m]} for m in impl]
    # Source-level include scan is not the compiler trace and includes tests.
    module_edges=[{'from':a,'to':b,'occurrences':n,'in_design_policy':b in graph.get(a,[])} for (a,b),n in sorted(include_pairs.items())]
    # Bounded cross-review work is specified by topic and exact anchors; P05
    # creates dedicated execution units, rather than traversing every raw link.
    topics=[
      ('X01','Board identity, historical C3 and build target', ['docs/adr/0080-corrected-two-esp32-reference-boards.md','docs/research/DUAL_PLATFORM_BASELINE.md','docs/research/REFERENCE_HARDWARE.json','firmware/CMakeLists.txt','firmware/components/contracts/include/luma/contracts/reference_board_profile.hpp']),
      ('X02','Language, SDK candidates and qualification', ['docs/adr/0002-cpp20-native-esp-idf.md','docs/adr/0003-sdk6-toolchain-qualification.md','docs/architecture/TECHNOLOGY_STACK.md','docs/architecture/TOOLCHAIN_QUALIFICATION.md','firmware/main/CMakeLists.txt']),
      ('X03','Ownership, state, safe OFF and command commit', ['docs/architecture/RUNTIME_MODEL.md','docs/architecture/OPERATIONAL_CONTRACTS.md','firmware/main/runtime_control.hpp','firmware/main/runtime_root.hpp','firmware/components/control/include/luma/control/light_intent_owner.hpp']),
      ('X04','Resources, budgets, real time and power', ['docs/research/DUAL_RESOURCE_BUDGET.md','docs/architecture/RESOURCE_MANAGEMENT.md','firmware/components/resources/include/luma/resources/reservation_ledger.hpp','firmware/components/render/include/luma/render/power_governor.hpp','firmware/main/runtime_scheduler.hpp']),
      ('X05','Output leases, driver completion and quarantine', ['docs/architecture/FAULT_ISOLATION.md','firmware/main/leased_output_port.hpp','firmware/main/output_owner.hpp','firmware/components/contracts/include/luma/contracts/tx_lease.hpp','firmware/components/platform/include/luma/platform/callback_fence.hpp']),
      ('X06','Local microphone consent, stop and DSP', ['docs/architecture/SECURITY_MODEL.md','firmware/main/local_consent_authority.hpp','firmware/main/restartable_audio_port.hpp','firmware/main/audio_ingress.hpp','firmware/components/audio_dsp/include/luma/audio_dsp/stream_window.hpp','firmware/components/audio_dsp/include/luma/audio_dsp/reference_fft.hpp']),
      ('X07','Effects, geometry and render path', ['docs/research/LUMA_EFFECT_ENGINE_VISION.md','firmware/components/effects/include/luma/effects/basic_effects.hpp','firmware/components/domain/include/luma/domain/strip_mapping.hpp','firmware/components/render/include/luma/render/output_coordinator.hpp','firmware/components/render/include/luma/render/frame_pacer.hpp']),
      ('X08','HA/MQTT sessions, retained state and native reception', ['docs/architecture/HOME_ASSISTANT_INTEGRATION.md','docs/architecture/MQTT_PROTOCOL.md','docs/adr/0060-ack-bound-mqtt-state-repair.md','firmware/components/network/include/luma/network/mqtt_bootstrap.hpp','firmware/main/mqtt_native_receive.hpp']),
      ('X09','Preset catalog, durable history and scene admission', ['docs/architecture/MODULE_CONTRACTS.md','firmware/components/storage/include/luma/storage/preset_store.hpp','firmware/components/storage/include/luma/storage/preset_history_port.hpp','firmware/main/preset_catalog_access.hpp','firmware/main/scene_reference_commit.hpp']),
      ('X10','OTA authorization, journal and rollback', ['docs/architecture/VERSIONING_MIGRATION.md','firmware/components/lifecycle/include/luma/lifecycle/ota_admission.hpp','firmware/components/lifecycle/include/luma/lifecycle/ota_install.hpp','firmware/components/lifecycle/include/luma/lifecycle/intent_journal.hpp','firmware/components/lifecycle/include/luma/lifecycle/signed_ota_handoff.hpp']),
      ('X11','Actual native composition and missing adapters', ['firmware/CMakeLists.txt','firmware/main/qualification_main.cpp','firmware/main/qualification_core.cpp','firmware/main/runtime_root.hpp','docs/research/FEATURE_DECISIONS.md']),
      ('X12','Architecture design vs actual build and guards', ['docs/architecture/dependency-policy.json','docs/architecture/ARCHITECTURE_GUARD.md','tools/architecture_guard/host_includes.py','tools/architecture_guard/native_direct_edges.py','firmware/main/CMakeLists.txt']),
      ('X13','Test oracle reliability and coverage', ['docs/adr/0079-bounded-host-mutation-regression.md','docs/architecture/TEST_STRATEGY.md','tests/unit/CMakeLists.txt','tests/qualification/CMakeLists.txt','tools/run_host_qualification.py']),
      ('X14','Task status, gates, risks and evidence', ['docs/adr/0006-focused-development-execution.md','docs/planning/work-packages.json','docs/planning/TRACEABILITY_MATRIX.md','docs/planning/PROGRESS.md','docs/planning/BLOCKERS.md','docs/validation/EVIDENCE_INDEX.md']),
      ('X15','Optimization profile and SDK evidence', ['docs/architecture/TOOLCHAIN_QUALIFICATION.md','tools/run_optimization_comparison.py','docs/validation/EV-ESP32-135BA-public-runner-native-pair-pass-strict-argv-fail.md','docs/validation/EVIDENCE_INDEX.md']),
      ('X16','Research vs live requirements and WLED evidence', ['docs/research/INDEX.md','docs/research/77-LUMA-MASTER-BLUEPRINT.md','docs/research/DUAL_RESEARCH_AUDIT.md','docs/research/PLATFORM_PARITY.md','docs/research/ACCEPTANCE_CRITERIA.md']),
      ('X17','Security, licensing, physical and release authorization', ['AGENTS.md','docs/architecture/SECURITY_MODEL.md','docs/planning/PROVENANCE.md','docs/planning/BLOCKERS.md','docs/architecture/DEFINITION_OF_DONE.md']),
    ]
    obligations=[]
    for id,title,pp in topics:
        anchors=[anchor('dev',p) for p in pp]
        obligations.append(dict(id=id,title=title,anchors=anchors,eligible_after=max(a['last_package'] for a in anchors),status='PLANNED_NOT_REVIEWED',execution_assignment='P05/P06 allocate bounded cross-review from completed notes; no hidden work in READ package'))
    pp='firmware/components/network/include/luma/network/mqtt_bootstrap.hpp'
    a=[anchor('dev',pp),anchor('validation',pp),anchor('dev','docs/adr/0060-ack-bound-mqtt-state-repair.md')]
    obligations.append(dict(id='X18',title='Independent validation branch ACK-repair equivalence',anchors=a,eligible_after=max(x['last_package'] for x in a),status='PLANNED_NOT_REVIEWED',execution_assignment='P05/P06 bounded cross-review; no equivalence inferred'))
    files={};shards=[]
    # Keep path-oriented shards, one path record may carry many navigation edges.
    for ref in refs:
        rows=[n for n in all_nodes if n['ref']==ref]
        for i in range(0,len(rows),12):
            batch=rows[i:i+12];name=f'{OUT}/{ref}-{i//12+1:03d}.json'
            raw=encoded(batch);files[name]=raw
            shards.append(dict(path=name,ref=ref,first_path=batch[0]['path'],last_path=batch[-1]['path'],count=len(batch),sha256=hashlib.sha256(raw).hexdigest()))
    files[f'{OUT}/ADR.json']=encoded(sorted(adr_rows,key=lambda r:r['id']))
    files[f'{OUT}/CROSS-REVIEW.json']=encoded(obligations)
    files[f'{OUT}/PACKAGE-NAVIGATION.json']=encoded([{'package':p['id'],'mentions':dict(sorted(package_counts[p['id']].items()))} for p in packages])
    files[f'{OUT}/DECLARED-GRAPHS.json']=encoded(dict(design_graph=graph,design_status=declared['status'],design_nodes=len(graph),design_edges=sum(len(x) for x in graph.values()),cmake_component_checks=policy_checks,lexical_include_edges=module_edges,work_package_graph=wp_graph,work_package_dependency_semantics=wp['dependency_semantics'],work_package_count=len(wp_graph),task_count=len(tasks),work_package_edges=sum(len(x) for x in wp_graph.values()),task_ids=sorted(tasks),note='DAG checks apply to declared graphs, not complete dynamic code dependencies. No compiler trace or product evidence generated.'))
    report=dict(schema=1,status='P04_NAVIGATION_VERIFIED_NOT_SEMANTIC',baseline_id=scope['baseline_id'],baseline_commit=scope['baseline_commit'],plan_version=plan['version'],plan_ordered_sha256=plan['ordered_sha256'],plan_packages=len(packages),paths=len(all_nodes),unique_blobs=len(data),aliases=len(all_nodes)-len(data),adr_count=len(adr_rows),counts=dict(sorted(counts.items())),unresolved=dict(sorted(unresolved.items())),schedule_relationships=dict(sorted(timing.items())),declared_design_nodes=len(graph),declared_design_edges=sum(len(x) for x in graph.values()),implemented_component_dirs=impl,design_roles_without_component_dir=sorted(set(graph)-set(impl)-{'app'}),cmake_component_matches=sum(x['match'] for x in policy_checks),cmake_components=len(policy_checks),declared_work_packages=len(wp_graph),declared_work_edges=sum(len(x) for x in wp_graph.values()),declared_tasks=len(tasks),cross_review_topics=len(obligations),authority_anchors=[anchor('dev',p) for p in AUTH],shards=shards,related_files=[dict(path=n,sha256=hashlib.sha256(raw).hexdigest()) for n,raw in files.items() if n not in {s['path'] for s in shards}],limitations=['Navigation is lexical; not full semantic dependencies, compiler include search or test coverage. ADR mentions do not imply replacement. Evidence/ task ID mentions do not prove completion. Relative link anchors are not checked. External or unresolved targets are recorded, not assumed errors.','All paths and roles have assigned canonical source packages. The predecessor schedule is unchanged; forward links are deferred to eligible later package, not hard edges causing cycles. P05/P06 allocate bounded explicit cross-review and gate units.'],source_executed=False,semantic_credit=0)
    files[f'{OUT}/INDEX.json']=encoded(report)
    return files,report

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('workspace',type=Path);ap.add_argument('--write',action='store_true');args=ap.parse_args()
    root=args.workspace.resolve();files,report=make(root)
    if args.write:
        require(not (root/OUT).exists(),'dependency index exists')
        for path,raw in files.items():
            out=root/path;out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(raw)
    else:
        require({str(p.relative_to(root)) for p in (root/OUT).glob('*.json')}==set(files),'index file set changed')
        for path,raw in files.items():require((root/path).read_bytes()==raw,'regeneration differs '+path)
    print(json.dumps({k:v for k,v in report.items() if k not in ('shards','authority_anchors','related_files')},indent=2))
if __name__=='__main__':main()
