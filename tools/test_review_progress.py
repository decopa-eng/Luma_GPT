import unittest
import copy
from review_progress import counters,forecast,verify_records,digest,sha,id_digest,locator_ok
from plan_acceptance import RUBRICS
from plan_workload import encoded
class ProgressTests(unittest.TestCase):
    def setUp(self):
        self.s=dict(blob='a'*40,ref='dev',path='a.hpp',start=0,end=2,first_line=1,last_line=1,line_count=1,part=1,parts=1,alias_paths=[])
        self.u=dict(id='R3-0001',ordinal=1,phase='01',kind='READ',inputs=[],source_credit=1,source_bytes=2,source=dict(id='R3-0001',profile='code',slices=[self.s]))
        self.g=dict(id='R3-0002',ordinal=2,phase='10',kind='RECONCILE',inputs=['R3-0001'],source_credit=0)
        self.rows=[self.u,self.g]
        self.sch=dict(ordered_sha256='s',baseline_commit='b',counts={'READ':1,'RECONCILE':1},topic_roots={},legacy={},fact_classes=['CONTRACT'])
        self.loc=dict(baseline_commit='b',ref='dev',path='a.hpp',blob='a'*40,line_start=1,line_end=1)
        self.r=dict(unit_id='R3-0001',kind='READ',status='DONE',tests='NOT_RUN',semantic_attestation=True,notes='review/execution/records/R3-0001.md',capsule='summary',finding_ids=[],question_ids=[],evidence=[],slices=[dict(self.s,verified=True,read=True,checks={k:dict(state='OBSERVED',analysis='specific',line=1) for k in RUBRICS['code']},alias_notes={},branch_context='dev',continuation_note='end')],inputs=[],input_record_hashes=[],schedule_sha256='s',baseline_commit='b',facts=[dict(fact_id='FCT-R3-0001-001',class_='CONTRACT',subject_id='x',statement='contract',source_locator=self.loc,authority_or_evidence_class='STATIC_SOURCE',limitations='static only',related_ids=[])],fact_refs=[],questions=[],findings=[],legacy_dispositions=[],cumulative_ids=dict(facts=id_digest({'FCT-R3-0001-001'}),questions=id_digest(set()),findings=id_digest(set())))
        self.r['facts'][0]['class']='CONTRACT'
        self.records={};self.entries=[]
    def append(self,r):
        raw=encoded(r);notes=b'full technical notes\n'
        id=r['unit_id'];prev=self.entries[-1]['prefix_chain'] if self.entries else '0'*64
        e=dict(unit_id=id,ordinal=len(self.entries)+1,status='DONE',record_sha256=sha(raw),notes_sha256=sha(notes))
        e['prefix_chain']=digest(dict(previous=prev,unit_id=id,record_sha256=e['record_sha256'],notes_sha256=e['notes_sha256']))
        self.entries.append(e);self.records[id]=(raw,notes)
    def verify(self,complete=False):return verify_records(self.sch,self.rows,self.entries,self.records.__getitem__,complete)
    def gate(self):
        r=dict(self.r,unit_id='R3-0002',kind='RECONCILE',notes='review/execution/records/R3-0002.md',slices=[],inputs=['R3-0001'],input_record_hashes=[dict(unit_id='R3-0001',record_sha256=self.entries[0]['record_sha256'])],facts=[],analysis='final',disposition='SUPPORTED_IN_SCOPE',open_items_accounted=True,product_accepted=False)
        r['mechanical_receipt']=dict(prefix_count=1,prefix_chain=self.entries[0]['prefix_chain'],inputs=r['input_record_hashes'],cumulative_ids=r['cumulative_ids'],product_accepted=False)
        return r
    def test_zero(self):self.assertEqual(self.verify()['progress']['remaining_units'],2)
    def test_forecast(self):
        self.assertEqual(forecast(self.sch,self.rows,0,1)['next_unit'],'R3-0002')
        self.assertEqual(forecast(self.sch,self.rows,1,9)['excess_turns'],8)
    def test_negative_n(self):
        with self.assertRaises(ValueError):forecast(self.sch,self.rows,0,-1)
    def test_valid_read(self):
        self.append(self.r);self.assertEqual(self.verify()['progress']['completed_blobs'],1)
    def test_complete(self):
        self.append(self.r);self.append(self.gate());self.assertEqual(self.verify(True)['progress']['remaining_units'],0)
    def test_wrong_hash(self):
        self.append(self.r);self.entries[0]['notes_sha256']='x'
        with self.assertRaises(ValueError):self.verify()
    def test_wrong_prefix(self):
        self.append(self.r);self.entries[0]['unit_id']='R3-0002'
        with self.assertRaises(ValueError):self.verify()
    def test_forged_chain(self):
        self.append(self.r);self.entries[0]['prefix_chain']='x'
        with self.assertRaises(ValueError):self.verify()
    def test_bad_fact_locator(self):
        self.r['facts'][0]['source_locator']=dict(self.loc,line_end=2);self.append(self.r)
        with self.assertRaises(ValueError):self.verify()
    def test_rollup_loss(self):
        self.append(self.r);g=self.gate();g['cumulative_ids']=dict(facts=id_digest(set()),questions=id_digest(set()),findings=id_digest(set()));self.append(g)
        with self.assertRaises(ValueError):self.verify()
    def test_wrong_child_hash(self):
        self.append(self.r);g=self.gate();g['input_record_hashes'][0]['record_sha256']='x';self.append(g)
        with self.assertRaises(ValueError):self.verify()
    def test_wrong_gate_receipt(self):
        self.append(self.r);g=self.gate();g['mechanical_receipt']['prefix_count']=0;self.append(g)
        with self.assertRaises(ValueError):self.verify()
    def test_incomplete(self):
        self.append(self.r)
        with self.assertRaises(ValueError):self.verify(True)
    def open_question(self,owner):
        q='Q-R3-0001-001';self.r['questions']=[dict(id=q,op='OPEN',status='OPEN_REQUIRED_REVIEW',analysis='question',severity='HIGH',owner_unit=owner,source_locator=self.loc)]
        self.r['question_ids']=[q];self.r['cumulative_ids']['questions']=id_digest({q})
    def test_due_question(self):
        self.open_question('R3-0001');self.append(self.r)
        with self.assertRaises(ValueError):self.verify()
    def test_future_question(self):
        self.open_question('R3-0002');self.append(self.r)
        self.assertEqual(self.verify()['open_required'],1)
        g=self.gate();g['questions']=[dict(id='Q-R3-0001-001',op='DISPOSE',status='MISSING_EVIDENCE_DOCUMENTED',analysis='missing native evidence',severity='HIGH',source_locator=self.loc)]
        self.append(g);self.assertEqual(self.verify(True)['open_required'],0)
    def test_unresolved_question(self):
        self.open_question('R3-0002');self.append(self.r);g=self.gate();g['questions']=[];self.append(g)
        with self.assertRaises(ValueError):self.verify()
    def test_legacy_required(self):
        self.sch['legacy']={'LG-001':['R3-0002']};self.append(self.r);self.append(self.gate())
        with self.assertRaises(ValueError):self.verify()
    def test_locator_across_contiguous(self):
        locator_ok(dict(self.loc,line_end=4),{('dev','a.hpp','a'*40):[(1,2),(3,4)]},self.sch)
    def test_locator_gap(self):
        with self.assertRaises(ValueError):locator_ok(dict(self.loc,line_end=4),{('dev','a.hpp','a'*40):[(1,2),(4,4)]},self.sch)
if __name__=='__main__':unittest.main(verbosity=2)
