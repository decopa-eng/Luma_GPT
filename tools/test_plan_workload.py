import unittest
import hashlib
from plan_workload import profile,raw_lines,split_blob,fits,zero,PROFILES
def loc(data,path='a.hpp'):
    return {'blob':hashlib.sha1(b'blob '+str(len(data)).encode()+b'\0'+data).hexdigest(),'ref':'dev','path':path}
class WorkloadTests(unittest.TestCase):
    def check_split(self,data,kind,path='a.hpp'):
        p=split_blob(data,loc(data,path),kind,['alias'])
        self.assertEqual(b''.join(data[s['start']:s['end']] for s in p),data)
        self.assertEqual(sum(s['line_count'] for s in p),len(raw_lines(data)))
        self.assertTrue(all(fits(s['workload'],kind,1) for s in p))
        self.assertEqual([s['alias_paths'] for s in p],[[]]*(len(p)-1)+[['alias']])
        return p
    def test_short_file(self): self.assertEqual(len(self.check_split(b'one\ntwo\n','code')),1)
    def test_unicode(self): self.check_split('a\nTürkçe\nz'.encode(),'decision','a.md')
    def test_lf_only(self): self.assertEqual(raw_lines(b'a\r\nb\rc\n'),[b'a\r\n',b'b\rc\n'])
    def test_dense_code(self):
        p=self.check_split(b'if (x && y) { require(auth); return false; }\n'*100,'code')
        self.assertGreater(len(p),1);self.assertLess(p[0]['line_count'],100)
    def test_many_lines(self): self.assertGreaterEqual(len(self.check_split(b'x\n'*401,'data','a.json')),3)
    def test_long_document(self): self.check_split((b'x'*3500+b'\n')*9,'history','a.md')
    def test_heading_hint(self):
        p=self.check_split(b'a\n'*50+b'## Next\n'+b'x\n'*60,'decision','a.md')
        self.assertEqual(p[0]['end_boundary'],'BEFORE_HEADING')
    def test_empty_rejected(self):
        with self.assertRaises(ValueError): split_blob(b'',loc(b''),'code',[])
    def test_oversized_rejected(self):
        d=b'x'*(PROFILES['code']['max_bytes']+1)
        with self.assertRaises(ValueError): split_blob(d,loc(d),'code',[])
    def test_profiles(self):
        self.assertEqual(profile('tests/unit/x.cpp','06'),'test')
        self.assertEqual(profile('docs/research/x.md','07'),'history')
        self.assertEqual(profile('docs/architecture/x.md','02'),'decision')
        self.assertEqual(profile('docs/planning/work-packages.json','01'),'data')
        self.assertEqual(profile('firmware/CMakeLists.txt','05'),'code')
    def test_caps(self):
        m=zero();m['lines']=PROFILES['code']['max_lines']+1
        self.assertFalse(fits(m,'code',1));self.assertFalse(fits(zero(),'code',4))
    def test_output_cap(self):
        m=zero();m['output_bytes']=PROFILES['code']['max_output_bytes']+1
        self.assertFalse(fits(m,'code',1))
if __name__=='__main__': unittest.main(verbosity=2)
