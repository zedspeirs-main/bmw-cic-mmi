"""Static gate regression: expected new imports and missing APIs cannot pass."""
import unittest
from check_libcicaa_abi import compare, WIRED, RADIO

class ReferenceGate(unittest.TestCase):
    def setUp(self):
        self.base={"exports":WIRED, "imports":{"read"}, "needed":["libc.so.2"],
                   "soname":"libcicaa.so","load_alignments":[4096],
                   "dynamic_tags":["HASH"],"relocations":["R_SH_JMP_SLOT"],
                   "elf_flags":9,"linux_versions":False}
    def test_self(self):
        self.assertTrue(compare(self.base,self.base)["reference_gate_passed"])
    def test_wireless_missing(self):
        self.assertEqual(set(compare(self.base,self.base,True)["missing_api"]),RADIO)
    def test_missing_wired(self):
        result=compare(self.base,dict(self.base,exports=set()))
        self.assertEqual(set(result["missing_api"]),WIRED)
        self.assertFalse(result["reference_gate_passed"])
    def test_new_symbol(self):
        self.assertFalse(compare(self.base,dict(self.base,imports={"read","send"}))["reference_gate_passed"])
    def test_new_dependency(self):
        self.assertFalse(compare(self.base,dict(self.base,needed=["libc.so.2","libsocket.so.2"]))["reference_gate_passed"])
    def test_new_reloc(self):
        self.assertFalse(compare(self.base,dict(self.base,relocations=["R_SH_COPY"]))["reference_gate_passed"])
    def test_linux(self):
        self.assertFalse(compare(self.base,dict(self.base,linux_versions=True))["reference_gate_passed"])
    def test_align(self):
        self.assertFalse(compare(self.base,dict(self.base,load_alignments=[65536]))["reference_gate_passed"])

if __name__=="__main__":
    unittest.main()
