import subprocess
import tempfile
import time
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

    def test_conflicting_success_and_error(self):
        rc, progress, _ = self.run_case("aa", "PREFLIGHT=PASS\nALPHA_EXIT=0", "INSTALL_RESULT=PASS\nNO_CHANGE=YES\nERROR=EXAMPLE\nALPHA_EXIT=0")
        self.assertNotEqual(rc, 0)
        self.assertTrue(progress.startswith("ERR "))

    def test_live_stage_progress(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            pkg=root/"CICMMI216"
            pkg.mkdir()
            (pkg/"alpha.sh").write_text("""case "$1" in
CHECK) printf '%s\n' PREFLIGHT=PASS ALPHA_EXIT=0;;
INSTALL)
    echo BACKUP=PASS
    sleep 3
    echo FLASH_READONLY=PASS
    sleep 3
    printf '%s\n' INSTALL_RESULT=PASS CIC_RESTART_READY ALPHA_EXIT=0;;
esac
""")
            progress=root/"progress"
            child=subprocess.Popen(["sh",str(DISPATCH),"aa",d,str(progress),"sh"])
            seen=set()
            deadline=time.monotonic()+12
            try:
                while child.poll() is None and time.monotonic()<deadline:
                    if progress.exists():
                        value=progress.read_text().split(" ",1)[0].strip()
                        if value: seen.add(value)
                    time.sleep(.05)
                self.assertEqual(child.wait(timeout=2),0)
                self.assertIn("65",seen)
                self.assertIn("88",seen)
                self.assertTrue(progress.read_text().startswith("100 "))
            finally:
                if child.poll() is None:
                    child.terminate()
                    child.wait(timeout=5)

    def test_cancel(self):
        self.assertEqual(self.run_case("cancel", ""), (0, "", []))

    def test_carplay_rejected(self):
        rc, progress, calls = self.run_case("cpl", "")
        self.assertNotEqual(rc, 0)
        self.assertTrue(progress.startswith("ERR "))
        self.assertEqual(calls, [])

if __name__ == "__main__":
    unittest.main()
