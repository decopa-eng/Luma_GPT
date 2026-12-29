#!/usr/bin/env python3
"""Targeted P02 fixtures, independent of LUMA firmware."""
import copy
import hashlib
import unittest
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from read_review_slice import frozen_locator, read_slice, read_frozen_blob
from verify_frozen_scope import exact_inventory, compare_rows


def locator_fixture():
    sha='a'*40
    dest='sources/LB-TEST/dev'
    index={'baseline':{'repository':'decopa-eng/Luma_GPT','id':'LB-TEST','import_commit':sha},'refs':[{'key':'dev','branch':'main','commit':'b'*40,'frozen_repository':'decopa-eng/Luma_GPT','frozen_commit':sha,'frozen_prefix':dest+'/'}]}
    manifest={'baseline_id':'LB-TEST','destination_repository':'decopa-eng/Luma_GPT','import':{'commit':sha,'status':'VERIFIED'},'snapshots':[{'key':'dev','branch':'main','upstream_commit':'b'*40,'destination':dest}]}
    return index,manifest,{'ref':'dev','path':'x.hpp'}


def row(path, blob='a'*40, size=10):
    return {'path':path,'blob':blob,'bytes':size,'mode':'100644'}


class ScopeTests(unittest.TestCase):
    def test_frozen_locator(self):
        i,m,s=locator_fixture()
        self.assertEqual(frozen_locator(i,m,s),('a'*40,'sources/LB-TEST/dev/x.hpp'))
    def test_wrong_import_commit(self):
        i,m,s=locator_fixture()
        i['refs'][0]['frozen_commit']='c'*40
        with self.assertRaises(ValueError): frozen_locator(i,m,s)
    def test_wrong_prefix(self):
        i,m,s=locator_fixture()
        i['refs'][0]['frozen_prefix']='sources/elsewhere/'
        with self.assertRaises(ValueError): frozen_locator(i,m,s)
    def test_traversal(self):
        i,m,s=locator_fixture()
        s['path']='../x.hpp'
        with self.assertRaises(ValueError): frozen_locator(i,m,s)
    def test_no_plain_directory_fallback(self):
        i,m,s=locator_fixture()
        with self.assertRaises(ValueError): read_frozen_blob(Path('/nonexistent'),i,m,s)
    def test_exact_path_inventory(self):
        exact_inventory([row('b'),row('a')],[row('a'),row('b')])
    def test_same_count_wrong_blob_rejected(self):
        with self.assertRaises(ValueError): exact_inventory([row('a')],[row('a','b'*40)])
    def test_same_count_wrong_path_rejected(self):
        with self.assertRaises(ValueError): exact_inventory([row('a')],[row('b')])
    def test_duplicate_rejected(self):
        with self.assertRaises(ValueError): exact_inventory([row('a'),row('a')],[row('a'),row('b')])
    def test_delta_add_remove_modify(self):
        a=[row('a'),row('b'),row('old')]
        b=[row('a'),row('b','b'*40),row('new')]
        self.assertEqual(compare_rows(a,b),{'added':[row('new')],'removed':[row('old')],'modified':[{'before':row('b'),'after':row('b','b'*40)}]})
    def test_unchanged_delta(self):
        self.assertEqual(compare_rows([row('a')],[row('a')]),{'added':[],'removed':[],'modified':[]})
    def test_delta_duplicate(self):
        with self.assertRaises(ValueError): compare_rows([row('a'),row('a')],[])
    def test_exact_unicode_slice(self):
        data='a\nTürkçe\nz'.encode('utf-8')
        sha=hashlib.sha1(b'blob '+str(len(data)).encode('ascii')+b'\0'+data).hexdigest()
        s={'blob':sha,'blob_bytes':len(data),'start':2,'end':len(data),'first_line':2,'last_line':3,'line_count':2}
        self.assertEqual(read_slice(data,s),(2,3,'Türkçe\nz'))
        wrong=dict(s,first_line=1)
        with self.assertRaises(ValueError): read_slice(data,wrong)
    def test_changed_bytes_rejected(self):
        data=b'x\n'
        s={'blob':'0'*40,'blob_bytes':2,'start':0,'end':2,'first_line':1,'last_line':1,'line_count':1}
        with self.assertRaises(ValueError): read_slice(data,s)


if __name__=='__main__':
    unittest.main(verbosity=2)
