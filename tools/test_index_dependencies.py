import unittest
from index_dependencies import include_targets,link_target,dag,role
class DependencyTests(unittest.TestCase):
    def test_relative(self):self.assertEqual(include_targets('a/x.cpp','y.hpp','"',{'a/y.hpp'}),(['a/y.hpp'],'RELATIVE'))
    def test_include_root(self):self.assertEqual(include_targets('a/x.cpp','luma/m/y.hpp','<',{'firmware/components/m/include/luma/m/y.hpp'})[0],['firmware/components/m/include/luma/m/y.hpp'])
    def test_ambiguous(self):self.assertEqual(len(include_targets('a/x.cpp','y.hpp','"',{'b/y.hpp','c/y.hpp'})[0]),2)
    def test_external(self):self.assertEqual(include_targets('a/x.cpp','vector','<',set())[0],[])
    def test_link(self):self.assertEqual(link_target('docs/a.md','../README.md#scope',{'README.md'}),'README.md')
    def test_unresolved_link(self):self.assertEqual(link_target('docs/a.md','missing.md',set()),'')
    def test_external_link(self):self.assertIsNone(link_target('docs/a.md','https://example.com',set()))
    def test_dag(self):dag({'a':['b'],'b':[]})
    def test_cycle(self):
        with self.assertRaises(ValueError):dag({'a':['b'],'b':['a']})
    def test_unknown(self):
        with self.assertRaises(ValueError):dag({'a':['b']})
    def test_roles(self):
        self.assertEqual(role('dev','docs/adr/0080-corrected-two-esp32-reference-boards.md'),'APPROVED_HARDWARE_CORRECTION')
        self.assertEqual(role('validation','docs/adr/0080-corrected-two-esp32-reference-boards.md'),'ALTERNATE_SNAPSHOT_CONTEXT')
        self.assertEqual(role('dev','docs/research/77-LUMA-MASTER-BLUEPRINT.md'),'HISTORICAL_RESEARCH')
if __name__=='__main__':unittest.main(verbosity=2)
