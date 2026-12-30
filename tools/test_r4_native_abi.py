import copy
import json
import unittest

from check_r4_native_abi import compare, PROFILE, BASELINE, MAP


class R4NativeTests(unittest.TestCase):
    def setUp(self):
        self.profile = json.loads(PROFILE.read_text())
        self.base = self.profile["files"]["review/aa-backend/libcicaa.experimental.so"]

    def test_hash_binding_to_r4(self):
        baseline = json.loads(BASELINE.read_text())["files"]
        self.assertEqual(set(self.profile["files"]), set(MAP))
        for name, old in MAP.items():
            path = ("/mnt/EFS_RO/Hmi/data/ro/Plugins/" + old[6:]
                    if old.startswith("flash/") else "/mnt/hbdebug/" + old[4:])
            self.assertEqual(self.profile["files"][name]["sha256"], baseline[path]["sha256"])

    def test_additional_import_is_reported(self):
        cand = copy.deepcopy(self.base)
        cand["imports"].append("new_function")
        result = compare(self.base, cand)
        self.assertEqual(result["new_imports"], ["new_function"])
        self.assertEqual(result["blockers"], [])

    def test_removed_legacy_export(self):
        cand = copy.deepcopy(self.base)
        cand["exports"].remove("cicaa_transport_state")
        self.assertIn("removed_exports", compare(self.base, cand)["blockers"])

    def test_loader_changes(self):
        for key, value in (("needed", ["other.so"]), ("relocations", ["R_SH_NEW"]),
                           ("dynamic_tags", ["RELR"]), ("load_alignments", [65536]),
                           ("interpreter", ["/lib/ld-linux.so"]), ("flags", 0)):
            with self.subTest(key=key):
                cand = copy.deepcopy(self.base)
                cand[key] = value
                self.assertIn(key, compare(self.base, cand)["blockers"])


if __name__ == "__main__":
    unittest.main()
