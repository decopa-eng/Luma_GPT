import unittest
import copy
from review_gateway import page,wire,context,obligations,MAX_WIRE
from review_publish import prepare,verify_commit,verify_paths
import test_atomic_git_transaction as atomic
class GatewayTests(unittest.TestCase):
    def test_utf8_pages(self):
        raw='aç🙂z'.encode();pos=0;out=[]
        while pos<len(raw):
            x=page(raw,pos,4);out.append(x['text']);pos=x['end']
        self.assertEqual(''.join(out).encode(),raw)
    def test_bad_offset(self):
        with self.assertRaises(ValueError):page('ç'.encode(),1,4)
    def test_small_page(self):
        with self.assertRaises(ValueError):page('🙂'.encode(),0,1)
    def test_large_page(self):
        with self.assertRaises(ValueError):page(b'x',0,4097)
    def test_wire_no_truncation(self):
        with self.assertRaises(ValueError):wire({'text':'x'*MAX_WIRE})
    def test_context_missing(self):
        with self.assertRaises(ValueError):context({'kind':'CROSS','id':'C','inputs':['A']},lambda _:None,set())
    def test_context_capsule(self):
        with self.assertRaises(ValueError):context({'kind':'CROSS','id':'C','inputs':['A']},lambda _:(b'{"capsule":"'+b'x'*1001+b'"}',b''),{'A'})
    def test_due_only(self):
        u={'id':'A'};s={'legacy':{'LG-001':['A'],'LG-002':['B']}}
        i={'questions':{'Q1':[{'owner_unit':'A','status':'OPEN_REQUIRED_REVIEW'}],'Q2':[{'owner_unit':'B','status':'OPEN_REQUIRED_REVIEW'}],'Q3':[{'owner_unit':'A','status':'OPEN_REQUIRED_REVIEW'},{'status':'MISSING_EVIDENCE_DOCUMENTED'}]},'findings':{},'legacy_dispositions':{}}
        self.assertEqual({x['id'] for x in obligations(u,s,i)},{'Q1','LG-001'})
class PublishTests(atomic.AtomicGitTests):
    # Run only new publication checks here; inherited P07 tests are not repeated.
    def test_publish_exact(self):
        tx=self.plan('CLAIM',new_claim_id='claim-001',owner='agent-a')
        before=self.head();r=prepare(self.root,tx)
        self.assertEqual(self.head(),before)
        self.assertEqual(verify_commit(self.root,tx,r['proposed_commit']),r)
        self.assertEqual(self.current()['revision'],0)
    def test_forbidden_path(self):
        tx=self.plan('CLAIM',new_claim_id='claim-001',owner='agent-a')
        tx['files']['sources/x']=b'bad'
        with self.assertRaises(ValueError):prepare(self.root,tx)
    def test_modified_commit_rejected(self):
        tx=self.plan('CLAIM',new_claim_id='claim-001',owner='agent-a')
        modified=copy.deepcopy(tx);modified['files']['review/execution/STATE.json']=b'{}'
        r=prepare(self.root,modified)
        with self.assertRaises(ValueError):verify_commit(self.root,tx,r['proposed_commit'])
    def test_stale_base(self):
        tx=self.plan('CLAIM',new_claim_id='claim-001',owner='agent-a')
        self.claim('claim-002','agent-b')
        with self.assertRaises(ValueError):prepare(self.root,tx)
def suite():
    s=unittest.defaultTestLoader.loadTestsFromTestCase(GatewayTests)
    for name in ('test_publish_exact','test_forbidden_path','test_modified_commit_rejected','test_stale_base'):s.addTest(PublishTests(name))
    return s
if __name__=='__main__':
    result=unittest.TextTestRunner(verbosity=2).run(suite())
    raise SystemExit(0 if result.wasSuccessful() else 1)
