import copy
import unittest
from plan_acceptance import group_units,validate_record,FAN_IN,RUBRICS
class AcceptanceTests(unittest.TestCase):
    def setUp(self):
        self.s=dict(blob='a'*40,ref='dev',path='a.hpp',start=0,end=2,first_line=1,last_line=1,line_count=1,alias_paths=['b.hpp'])
        self.p=dict(id='R3-0001',profile='code',slices=[self.s])
        self.u=dict(id='R3-0001',kind='READ',inputs=[])
        self.r=dict(unit_id=self.u['id'],kind='READ',status='DONE',tests='NOT_RUN',semantic_attestation=True,notes='records/a.md',capsule='source summary',finding_ids=[],question_ids=[],evidence=[],slices=[dict(self.s,verified=True,read=True,checks={k:dict(state='OBSERVED',analysis='source-specific observation',line=1) for k in RUBRICS['code']},alias_notes={'b.hpp':'role'},branch_context='dev role',continuation_note='file end')],inputs=[])
    def test_valid(self):self.assertTrue(validate_record(self.u,self.r,self.p))
    def test_unread(self):
        self.r['slices'][0]['read']=False
        with self.assertRaises(ValueError):validate_record(self.u,self.r,self.p)
    def test_wrong_source_line(self):
        self.r['slices'][0]['first_line']=2
        with self.assertRaises(ValueError):validate_record(self.u,self.r,self.p)
    def test_missing_rubric(self):
        self.r['slices'][0]['checks'].pop('failure_safety')
        with self.assertRaises(ValueError):validate_record(self.u,self.r,self.p)
    def test_invalid_anchor(self):
        self.r['slices'][0]['checks']['failure_safety']['line']=2
        with self.assertRaises(ValueError):validate_record(self.u,self.r,self.p)
    def test_open_without_question(self):
        self.r['slices'][0]['checks']['failure_safety']['state']='OPEN'
        with self.assertRaises(ValueError):validate_record(self.u,self.r,self.p)
    def test_alias_missing(self):
        self.r['slices'][0]['alias_notes']={}
        with self.assertRaises(ValueError):validate_record(self.u,self.r,self.p)
    def test_capsule_utf8_limit(self):
        self.r['capsule']='ç'*501
        with self.assertRaises(ValueError):validate_record(self.u,self.r,self.p)
    def test_fake_test_pass(self):
        self.r['tests']='PASS'
        with self.assertRaises(ValueError):validate_record(self.u,self.r,self.p)
    def test_design_pass(self):
        self.r['evidence']=[dict(class_='DESIGN',scope='x',locator='x',observed_result='PASS_RECORDED',executed_this_turn=False)]
        self.r['evidence'][0]['class']='DESIGN'
        with self.assertRaises(ValueError):validate_record(self.u,self.r,self.p)
    def test_group_bound_and_coverage(self):
        nodes={}
        def create(inputs,root):
            self.assertLessEqual(len(inputs),FAN_IN)
            id='G'+str(len(nodes));nodes[id]=inputs;return id
        root=group_units([str(i) for i in range(429)],create)
        def leaves(id):return [v for n in nodes[id] for v in leaves(n)] if id in nodes else [id]
        self.assertEqual(leaves(root),[str(i) for i in range(429)])
    def test_duplicate_group(self):
        with self.assertRaises(ValueError):group_units(['a','a'],lambda a,b:'x')
    def test_cross(self):
        u=dict(id='C-X01-001',kind='CROSS',topic='X01',inputs=['R3-0001'])
        r=dict(self.r,unit_id=u['id'],kind='CROSS',topic='X01',inputs=u['inputs'],slices=[],analysis='comparison',disposition='MISSING_EVIDENCE',open_items_accounted=True)
        self.assertTrue(validate_record(u,r))
        r['inputs']=[]
        with self.assertRaises(ValueError):validate_record(u,r)
    def test_gate_no_product_pass(self):
        u=dict(id='G1',kind='GATE',inputs=['A1'])
        r=dict(self.r,unit_id='G1',kind='GATE',inputs=['A1'],slices=[],analysis='phase summary',disposition='SUPPORTED_IN_SCOPE',open_items_accounted=True,mechanical_receipt='receipt',product_accepted=False)
        self.assertTrue(validate_record(u,r))
        r['product_accepted']=True
        with self.assertRaises(ValueError):validate_record(u,r)
if __name__=='__main__':unittest.main(verbosity=2)
