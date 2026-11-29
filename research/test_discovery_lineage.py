"""Synthetic regression cases for the isolated pointer-scan experiment."""
import struct
from types import SimpleNamespace as Obj
import unittest

from audit_discovery_lineage import experiment_excludes_resource
from tools.disasm.functions import FunctionDetector


class PointerScanExperiment(unittest.TestCase):
    def run_scan(self, source_name, source_data, filtered, explicit=False):
        code = Obj(name='.text', virtual_addr=0x1000, virtual_size=0x100,
                   executable=True)
        source = Obj(name=source_name, virtual_addr=0x2000,
                     virtual_size=len(source_data), executable=False)
        def read(section):
            if section is not source:
                return b'\xc3' * 0x100
            return (None if filtered and experiment_excludes_resource(section, source_data)
                    else source_data)
        det = FunctionDetector.__new__(FunctionDetector)
        det.image = Obj(sections=[code, source], get_section_data=read,
                        get_section_at_va=lambda va: code if 0x1000<=va<0x1100 else source)
        det.engine = Obj(instructions={0x1010:Obj(mnemonic='ret')})
        parent = Obj(start=0x1000, end=0x1040)
        det.functions = {0x1000:parent}
        if explicit:
            det.functions[0x1010]=Obj(start=0x1010,end=0x1040)
        det._candidates = {}
        det._alias_entries = {}
        det._pass_data_ptr_targets([code])
        self.assertIs(det.functions[0x1000],parent)
        self.assertEqual(parent.end,0x1040)
        return det

    def test_resource_word_is_only_removed_in_experiment(self):
        data=b'XPR0'+struct.pack('<I',0x1010)
        self.assertIn(0x1010,self.run_scan('$$XTIMAGE',data,False)._alias_entries)
        self.assertNotIn(0x1010,self.run_scan('$$XTIMAGE',data,True)._alias_entries)

    def test_ordinary_data_callback_and_shared_entry_are_retained(self):
        for name in ('.rdata','.data'):
            with self.subTest(name=name):
                self.assertEqual(self.run_scan(name,struct.pack('<I',0x1010),True)
                                 ._alias_entries[0x1010],0x1040)

    def test_name_or_magic_alone_is_not_excluded(self):
        for name,data in [('$$XTIMAGE',b'OTHER123'+struct.pack('<I',0x1010)),
                          ('.rdata',b'XPR0'+struct.pack('<I',0x1010))]:
            with self.subTest(name=name):
                self.assertIn(0x1010,self.run_scan(name,data,True)._alias_entries)

    def test_explicit_entry_survives_resource_exclusion(self):
        det=self.run_scan('$$XSIMAGE',b'XPR0'+struct.pack('<I',0x1010),True,True)
        self.assertIn(0x1010,det.functions)
        self.assertNotIn(0x1010,det._alias_entries)


if __name__=='__main__':
    unittest.main()
