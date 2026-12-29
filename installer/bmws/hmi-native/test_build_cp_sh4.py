import json
from pathlib import Path
import tempfile
import unittest
from build_cp_sh4 import PROFILE, allowed_imports, check_imports, check_elf

class BuildChecks(unittest.TestCase):
    def setUp(self):
        self.profile=json.loads(PROFILE.read_text())
    def test_reference_imports(self):
        check_imports(allowed_imports(self.profile),self.profile)
    def test_reject_unknown_libc_and_linux(self):
        for name in ("__libc_start_main","pthread_create@GLIBC_2.34","unverified_function"):
            with self.assertRaises(ValueError):
                check_imports({name},self.profile)
    def test_reject_wrong_elf(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"not-a-plugin.so"
            p.write_bytes(b"not an executable")
            with self.assertRaises(ValueError):
                check_elf(p,self.profile)
    def test_provider_order(self):
        self.assertEqual(list(self.profile["providers"]),["libCoreFramework.A.so","libAppFramework.A.so","libecpp-ne.so.4","libc.so.2"])
        symbols=[s for names in self.profile["providers"].values() for s in names]
        self.assertEqual(len(symbols),len(set(symbols)))
    def test_only_field_known_extra_relocation(self):
        self.assertEqual(self.profile["additional_field_proven_relocations"],["R_SH_RELATIVE"])
