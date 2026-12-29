import copy
import unittest
from review_transaction import validate_lifecycle,cursor_ok,checkpoint_ok
from review_progress import sha
from plan_workload import encoded
class LifecycleTests(unittest.TestCase):
    def setUp(self):
        self.rows=[dict(id='A',kind='READ',source=dict(slices=[dict(line_count=3),dict(line_count=2)]),inputs=[]),dict(id='B',kind='RECONCILE',inputs=['A'])]
        self.s=dict(revision=0,claim=None,checkpoint=None,progress=dict(completed_units=0),schedule_sha256='s',execution_paused=False,status='READY')
        self.events=[];self.at=[];self.drafts={};self.head='a'*40
    def verify(self):return validate_lifecycle(self.s,self.rows,self.at,self.events,self.drafts.__getitem__)
    def event(self,action,**extra):
        e=dict(revision=len(self.events)+1,base_head=self.head,unit_id=self.rows[self.s['progress']['completed_units']]['id'],action=action,**extra)
        self.events.append(e);self.s['revision']=e['revision'];return e
    def claim(self,id='claim-001',owner='agent-a',takeover=False):
        c=dict(id=id,owner=owner,unit_id='A',generation=len(self.events)+1,base_head=self.head)
        if takeover:
            prev=self.s['claim'];self.at.append(dict(unit_id='A',claim_id=prev['id'],owner=prev['owner'],outcome='BLOCKED',reason='owner authorized',checkpoint=self.s['checkpoint']))
            self.event('TAKEOVER',claim=c,prior_claim=prev['id'],authorization='user request',reason='owner authorized')
        else:self.event('CLAIM',claim=c)
        self.s['claim']=c;self.s['status']='IN_PROGRESS'
    def checkpoint(self,item=0,offset=1):
        c=self.s['claim'];d=dict(unit_id='A',schedule_sha256='s',cursor=dict(item=item,offset=offset),notes='saved notes',observations=['finding'],remaining='remaining review',tests='NOT_RUN',semantic_credit=0)
        raw=encoded(d);path=f"review/execution/drafts/{len(self.events)+1:06d}.json"
        cp=dict(unit_id='A',schedule_sha256='s',cursor=d['cursor'],path=path,sha256=sha(raw))
        self.drafts[path]=raw;self.event('CHECKPOINT',claim_id=c['id'],owner=c['owner'],checkpoint=cp);self.s['checkpoint']=cp
    def close(self,outcome):
        c=self.s['claim'];a=dict(unit_id='A',claim_id=c['id'],owner=c['owner'],outcome=outcome,checkpoint=self.s['checkpoint'])
        if outcome=='DONE':
            a['record_sha256']='h';self.event('DONE',claim_id=c['id'],owner=c['owner'],record_sha256='h')
            self.s['progress']['completed_units']=1;self.s['checkpoint']=None;self.s['status']='READY'
        else:
            a['reason']='handoff';self.event(outcome,claim_id=c['id'],owner=c['owner'],reason='handoff');self.s['status']=outcome
        self.at.append(a);self.s['claim']=None
    def test_empty(self):self.assertEqual(self.verify()['revision'],0)
    def test_claim(self):self.claim();self.assertEqual(self.verify()['claim']['owner'],'agent-a')
    def test_duplicate_claim(self):
        self.claim();self.claim('claim-002')
        with self.assertRaises(ValueError):self.verify()
    def test_saved_resume(self):
        self.claim();self.checkpoint();self.close('PARTIAL');self.claim('claim-002','agent-b')
        self.assertEqual(self.verify()['checkpoint']['cursor'],dict(item=0,offset=1))
    def test_takeover(self):
        self.claim();self.checkpoint();self.claim('claim-002','agent-b',True)
        self.assertEqual(self.verify()['claim']['owner'],'agent-b')
    def test_stale_close(self):
        self.claim();self.claim('claim-002','agent-b',True);self.close('DONE');self.events[-1]['claim_id']='claim-001'
        with self.assertRaises(ValueError):self.verify()
    def test_takeover_no_permission(self):
        self.claim();self.claim('claim-002','agent-b',True);self.events[-1]['authorization']=''
        with self.assertRaises(ValueError):self.verify()
    def test_reused_claim(self):
        self.claim();self.close('BLOCKED');self.claim()
        with self.assertRaises(ValueError):self.verify()
    def test_regression(self):
        self.claim();self.checkpoint(1,1);self.checkpoint(0,1)
        with self.assertRaises(ValueError):self.verify()
    def test_changed_draft(self):
        self.claim();self.checkpoint();self.drafts[self.s['checkpoint']['path']]=b'changed'
        with self.assertRaises(ValueError):self.verify()
    def test_missing_partial_checkpoint(self):
        self.claim();self.close('PARTIAL')
        with self.assertRaises(ValueError):self.verify()
    def test_done(self):
        self.claim();self.checkpoint();self.close('DONE');self.assertIsNone(self.verify()['checkpoint'])
    def test_paused(self):
        self.s['execution_paused']=True;self.s['status']='PAUSED';self.verify()
        self.claim()
        with self.assertRaises(ValueError):self.verify()
    def test_revision(self):
        self.claim();self.s['revision']=8
        with self.assertRaises(ValueError):self.verify()
    def test_cursor(self):
        self.assertEqual(cursor_ok(self.rows[0],dict(item=2,offset=0)),(2,0))
        for c in (dict(item=0,offset=3),dict(item=2,offset=1),dict(item=-1,offset=0)):
            with self.assertRaises(ValueError):cursor_ok(self.rows[0],c)
    def test_forged_state(self):
        self.claim();self.s['claim']=None
        with self.assertRaises(ValueError):self.verify()
if __name__=='__main__':unittest.main(verbosity=2)
