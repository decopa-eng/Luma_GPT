import unittest
from execution_status import check_attempts,validate_state,build_index
class StatusTests(unittest.TestCase):
    def setUp(self):
        self.rows=[dict(id='A'),dict(id='B')]
        self.entries=[dict(record_sha256='h')]
        self.done=dict(attempt_no=1,unit_id='A',outcome='DONE',record_sha256='h')
    def test_done(self):self.assertEqual(check_attempts(self.rows,self.entries,[self.done])['DONE'],1)
    def test_partial_no_credit(self):
        a=dict(attempt_no=1,unit_id='A',outcome='PARTIAL',reason='checkpoint')
        b=dict(self.done,attempt_no=2)
        c=dict(attempt_no=3,unit_id='B',outcome='BLOCKED',reason='access')
        self.assertEqual(check_attempts(self.rows,self.entries,[a,b,c]),dict(total=3,DONE=1,PARTIAL=1,BLOCKED=1))
    def test_missing_attempt(self):
        with self.assertRaises(ValueError):check_attempts(self.rows,self.entries,[])
    def test_false_done(self):
        with self.assertRaises(ValueError):check_attempts(self.rows,[],[self.done])
    def test_wrong_attempt_target(self):
        with self.assertRaises(ValueError):check_attempts(self.rows,self.entries,[dict(self.done,unit_id='B')])
    def test_false_partial_credit(self):
        with self.assertRaises(ValueError):check_attempts(self.rows,[],[dict(self.done,outcome='PARTIAL',reason='x')])
    def state_fixture(self):
        sch=dict(version='V',ordered_sha256='s',baseline_id='b',baseline_commit='c',shards=[dict(path='shard',first_ordinal=1,last_ordinal=2)])
        result=dict(progress=dict(completed_units=0),prefix_chain='0'*64)
        at=dict(total=0,DONE=0,PARTIAL=0,BLOCKED=0)
        state=dict(plan_version='V',schedule_sha256='s',baseline_id='b',baseline_commit='c',progress=result['progress'].copy(),prefix_chain='0'*64,attempts=at.copy(),tests='NOT_RUN',product_accepted=False,next_shard='shard',status='PAUSED',execution_paused=True,claim=None,checkpoint=None)
        return state,sch,result,at
    def test_state(self):
        s,p,r,a=self.state_fixture();self.assertTrue(validate_state(s,p,self.rows,r,a))
    def test_inflated_progress(self):
        s,p,r,a=self.state_fixture();s['progress']['completed_units']=1
        with self.assertRaises(ValueError):validate_state(s,p,self.rows,r,a)
    def test_wrong_shard(self):
        s,p,r,a=self.state_fixture();s['next_shard']='other'
        with self.assertRaises(ValueError):validate_state(s,p,self.rows,r,a)
    def test_paused_attempt(self):
        s,p,r,a=self.state_fixture();a['total']=1;s['attempts']=a.copy()
        with self.assertRaises(ValueError):validate_state(s,p,self.rows,r,a)
    def test_empty_index(self):self.assertEqual(build_index(self.rows,lambda _:None,0)['facts'],{})
if __name__=='__main__':unittest.main(verbosity=2)
