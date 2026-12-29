import base64
import json
import unittest
from review_bridge import frames,execute,bound_request,REQUEST
from review_progress import sha
from plan_workload import encoded
import test_atomic_git_transaction as atomic
class FramesTests(unittest.TestCase):
    def test_frames(self):
        data=('Türkçe🙂'*500).encode()
        lines=frames(data,18000);raw=base64.b64decode(''.join(x.split(' ',2)[2] for x in lines[1:]))
        self.assertEqual(raw,data);self.assertIn('sha256='+sha(raw),lines[0])
    def test_cap(self):
        with self.assertRaises(ValueError):frames(b'a'*18001,18000)
class BridgeTests(atomic.AtomicGitTests):
    def request(self,obj,extra=False):
        self.put(REQUEST,encoded(dict(schema=1,expected_parent=self.head(),**obj)))
        if extra:self.put('unexpected.txt',b'bad')
        self.git('add','.');self.git('commit','-m','synthetic request')
    def test_proposal(self):
        req=self.req('CLAIM',new_claim_id='claim-001',owner='agent-a');req.pop('expected_head')
        self.request(dict(kind='proposal',transaction=req))
        h=self.head();lines=execute(self.root,h)
        raw=base64.b64decode(''.join(x.split(' ',2)[2] for x in lines[1:]))
        r=json.loads(raw)
        self.assertEqual(r['expected_head'],h);self.assertEqual(self.head(),h)
        self.assertEqual(self.current()['revision'],0)
        self.assertEqual(len(r['tree_elements']),2)
    def test_extra_path(self):
        self.request(dict(kind='query',action='status'),True)
        with self.assertRaises(ValueError):bound_request(self.root,self.head())
    def test_unknown_action(self):
        self.request(dict(kind='query',action='audit-source'))
        with self.assertRaises(ValueError):execute(self.root,self.head())
def suite():
    s=unittest.defaultTestLoader.loadTestsFromTestCase(FramesTests)
    for n in ('test_proposal','test_extra_path','test_unknown_action'):s.addTest(BridgeTests(n))
    return s
if __name__=='__main__':
    r=unittest.TextTestRunner(verbosity=2).run(suite());raise SystemExit(0 if r.wasSuccessful() else 1)
