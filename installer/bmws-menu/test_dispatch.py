import subprocess
import tempfile
import unittest
from pathlib import Path

DISPATCH = Path(__file__).with_name("dispatch.sh")

class DispatchTests(unittest.TestCase):
    def run_case(self, action, check, install="", check_rc=0, install_rc=0):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            pkg = root / "CICMMI216"
            pkg.mkdir()
            # Simulated payload only: no QNX mounts, no real flash.
            (pkg / "alpha.sh").write_text(f"""#!/bin/sh
printf '%s\n' "$1" >> "$2/calls"
case "$1" in
CHECK) printf '%s\n' '{check}'; exit {check_rc};;
INSTALL) printf '%s\n' '{install}'; exit {install_rc};;
esac
""")
            progress = root / "progress"
            p = subprocess.run(["sh", str(DISPATCH), action, d, str(progress), "sh"])
            calls = (root / "calls").read_text().splitlines() if (root / "calls").exists() else []
            return p.returncode, progress.read_text() if progress.exists() else "", calls

    def test_check_only(self):
        rc, progress, calls = self.run_case("check", "PREFLIGHT=PASS\nALPHA_EXIT=0")
        self.assertEqual((rc, calls), (0, ["CHECK"]))
        self.assertTrue(progress.startswith("100 "))

    def test_success(self):
        rc, progress, calls = self.run_case("aa", "PREFLIGHT=PASS\nALPHA_EXIT=0", "FLASH_READONLY=PASS\nINSTALL_RESULT=PASS\nCIC_RESTART_READY\nALPHA_EXIT=0")
        self.assertEqual((rc, calls), (0, ["CHECK", "INSTALL"]))
        self.assertTrue(progress.startswith("100 "))

    def test_no_change(self):
        rc, progress, _ = self.run_case("aa", "PREFLIGHT=PASS\nALPHA_EXIT=0", "INSTALL_RESULT=PASS\nNO_CHANGE=YES\nALPHA_EXIT=0")
        self.assertEqual(rc, 0)
        self.assertIn("Mar telepitve", progress)

    def test_failed_preflight(self):
        rc, progress, calls = self.run_case("aa", "ALPHA_EXIT=0")
        self.assertNotEqual(rc, 0)
        self.assertTrue(progress.startswith("ERR "))
        self.assertEqual(calls, ["CHECK"])

    def test_failed_install(self):
        rc, progress, calls = self.run_case("aa", "PREFLIGHT=PASS\nALPHA_EXIT=0", "INSTALL_RESULT=PASS\nALPHA_EXIT=0", install_rc=1)
        self.assertNotEqual(rc, 0)
        self.assertTrue(progress.startswith("ERR "))
        self.assertEqual(calls, ["CHECK", "INSTALL"])

    def test_missing_flash_proof(self):
        rc, progress, _ = self.run_case("aa", "PREFLIGHT=PASS\nALPHA_EXIT=0", "INSTALL_RESULT=PASS\nALPHA_EXIT=0")
        self.assertNotEqual(rc, 0)
        self.assertTrue(progress.startswith("ERR "))

    def test_cancel(self):
        self.assertEqual(self.run_case("cancel", ""), (0, "", []))

    def test_carplay_rejected(self):
        rc, progress, calls = self.run_case("cpl", "")
        self.assertNotEqual(rc, 0)
        self.assertTrue(progress.startswith("ERR "))
        self.assertEqual(calls, [])

if __name__ == "__main__":
    unittest.main()
