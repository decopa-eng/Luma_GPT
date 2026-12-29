"""Synthetic isolated Git transaction fixtures, never write to the real repository."""
import copy
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from review_transaction import transaction
from review_progress import counters,sha,git_blob,digest
from execution_status import snapshot
from plan_workload import encoded
import test_review_progress as progress_fixture

class AtomicGitTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name)
        f=progress_fixture.ProgressTests();f.setUp()
        self.rows=f.rows
        self.sch=dict(f.sch,version='FIXTURE',baseline_id='fixture',total_units=len(self.rows),ordered_sha256=digest(self.rows))
        raw=encoded(self.rows)
        self.sch['shards']=[dict(path='schedule/units.json',count=len(self.rows),first_ordinal=1,last_ordinal=len(self.rows),sha256=sha(raw))]
        self.put('schedule/units.json',raw)
        idx=encoded(self.sch);self.put('schedule/index.json',idx)
        self.state=dict(schema=1,plan_version='FIXTURE',schedule_index='schedule/index.json',schedule_index_blob=git_blob(idx),schedule_sha256=self.sch['ordered_sha256'],baseline_id='fixture',baseline_commit=self.sch['baseline_commit'],status='READY',execution_paused=False,revision=0,claim=None,checkpoint=None,progress=counters(self.sch,self.rows,0),prefix_chain='0'*64,attempts=dict(total=0,DONE=0,PARTIAL=0,BLOCKED=0),next_shard='schedule/units.json',tests='NOT_RUN',product_accepted=False)
        self.put('review/execution/STATE.json',encoded(self.state))
        self.put('review/preparation/STATE.json',encoded(dict(completed_rounds=10,execution_paused=False)))
        self.put('review/execution/FREEZE.json',encoded(dict(status='ACCEPTED',schedule_sha256=self.state['schedule_sha256'],schedule_index_blob=self.state['schedule_index_blob'],baseline_commit=self.state['baseline_commit'])))
        self.record=copy.deepcopy(f.r);self.record['schedule_sha256']=self.sch['ordered_sha256']
        self.git('init','-b','main');self.git('config','user.name','P07 fixture');self.git('config','user.email','fixture@example.invalid');self.git('add','.');self.git('commit','-m','synthetic genesis')
    def git(self,*args,input=None):
        return subprocess.check_output(['git','-C',str(self.root),*args],input=input,stderr=subprocess.PIPE).decode().strip()
    def put(self,p,raw):
        path=self.root/p;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(raw)
    def current(self):return json.loads((self.root/'review/execution/STATE.json').read_bytes())
    def head(self):return self.git('rev-parse','HEAD')
    def req(self,action,**kw):
        s=self.current()
        return dict(action=action,expected_head=self.head(),expected_revision=s['revision'],expected_unit=s['progress']['next_unit'],**kw)
    def plan(self,action,**kw):return transaction(self.root,self.head(),self.req(action,**kw))
    def prepare(self,tx):
        # Build a detached proposed commit via a separate index; do not change checked-out files.
        with tempfile.TemporaryDirectory() as tmp:
            env=dict(os.environ,GIT_INDEX_FILE=str(Path(tmp)/'index'))
            def g(*args,input=None):
                return subprocess.check_output(['git','-C',str(self.root),*args],input=input,env=env,stderr=subprocess.PIPE).decode().strip()
            g('read-tree',tx['expected_head'])
            for path,raw in tx['files'].items():
                h=g('hash-object','-w','--stdin',input=raw)
                g('update-index','--add','--cacheinfo','100644',h,path)
            return g('commit-tree',g('write-tree'),'-p',tx['expected_head'],'-m',tx['action'])
    def apply(self,tx):
        new=self.prepare(tx)
        self.git('update-ref','refs/heads/main',new,tx['expected_head'])
        self.git('reset','--hard',new)
        return snapshot(self.root)[0]
    def claim(self,id='claim-001',owner='agent-a'):return self.apply(self.plan('CLAIM',new_claim_id=id,owner=owner))
    def draft(self):
        c=self.current()['claim']
        d=dict(unit_id=self.rows[0]['id'],schedule_sha256=self.sch['ordered_sha256'],cursor=dict(item=1,offset=0),notes='synthetic draft',observations=['fixture only'],remaining='finish rubric',tests='NOT_RUN',semantic_credit=0)
        return self.apply(self.plan('CHECKPOINT',claim_id=c['id'],owner=c['owner'],draft=d))
    def test_competing_cas(self):
        a=self.plan('CLAIM',new_claim_id='claim-001',owner='agent-a')
        b=self.plan('CLAIM',new_claim_id='claim-002',owner='agent-b')
        self.apply(a);old=self.head()
        with self.assertRaises(subprocess.CalledProcessError):self.apply(b)
        self.assertEqual(self.head(),old);self.assertEqual(self.current()['claim']['id'],'claim-001')
        self.assertEqual(snapshot(self.root)[0]['verified']['progress']['completed_units'],0)
    def test_restart_takeover_done(self):
        self.claim();self.draft()
        # Reload persisted state, no conversation-local data.
        self.apply(self.plan('TAKEOVER',prior_claim='claim-001',new_claim_id='claim-002',owner='agent-b',authorization='synthetic owner grant',reason='interrupted'))
        self.assertEqual(self.current()['checkpoint']['cursor'],dict(item=1,offset=0))
        with self.assertRaises(ValueError):self.plan('DONE',claim_id='claim-001',owner='agent-a',record=self.record,notes='stale')
        self.record.update(claim_id='claim-002',agent='agent-b')
        result=self.apply(self.plan('DONE',claim_id='claim-002',owner='agent-b',record=self.record,notes='synthetic technical notes'))
        self.assertEqual(result['verified']['progress']['completed_units'],1)
        self.assertEqual(result['attempts'],dict(total=2,DONE=1,PARTIAL=0,BLOCKED=1))
        self.assertIsNone(self.current()['checkpoint'])
    def test_partial_resume(self):
        self.claim();self.draft()
        self.apply(self.plan('PARTIAL',claim_id='claim-001',owner='agent-a',reason='yield'))
        self.assertEqual(self.current()['progress']['completed_units'],0)
        self.claim('claim-002','agent-b')
        self.assertEqual(self.current()['checkpoint']['cursor'],dict(item=1,offset=0))
    def test_activation_missing(self):
        (self.root/'review/execution/FREEZE.json').unlink()
        with self.assertRaises((ValueError,FileNotFoundError)):self.plan('CLAIM',new_claim_id='claim-001',owner='agent-a')
    def test_orphan_draft(self):
        self.put('review/execution/drafts/999999.json',b'{}')
        with self.assertRaises(ValueError):snapshot(self.root)
    def test_stale_revision(self):
        r=self.req('CLAIM',new_claim_id='claim-002',owner='agent-b')
        self.claim()
        r['expected_head']=self.head()
        with self.assertRaises(ValueError):transaction(self.root,self.head(),r)
if __name__=='__main__':unittest.main(verbosity=2)
