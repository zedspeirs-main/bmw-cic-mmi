import os
from pathlib import Path
import subprocess
import tempfile
import unittest

HERE=Path(__file__).resolve().parent
PASS="DIRENT=PASS\nMAPDEBUG=PASS\nMAPINFO_MARKER=PASS\nPROCFS_SELF_PROBE=PASS\nMENU_DISABLED_UNVERIFIED_ABI"
class Probe(unittest.TestCase):
    def setUp(self):
        self.d=tempfile.TemporaryDirectory()
        self.addCleanup(self.d.cleanup)
        self.usb=Path(self.d.name)/"usb"
        self.tmp=Path(self.d.name)/"tmp"
        self.pay=self.usb/"BMWSPROBE"
        self.pay.mkdir(parents=True);self.tmp.mkdir()
        self.exe=self.pay/"bmws-instmenu.experimental"
        self.log=self.usb/"BMWSABI.TXT"
    def mock(self, output, status):
        self.exe.write_text("#!/bin/sh\n[ \"$#\" = 1 ] && [ \"$1\" = abi-probe ] || exit 99\nprintf '%s\\n' '"+output+"'\nexit "+str(status)+"\n")
    def start(self):
        return subprocess.run(["sh",str(HERE/"run-probe.sh"),str(self.usb),str(self.tmp)],capture_output=True,timeout=22).returncode
    def test_pass_cleanup(self):
        self.mock(PASS,0)
        self.assertEqual(self.start(),0)
        self.assertIn("PROBE_RESULT=PASS",self.log.read_text())
        self.assertIn("PROBE_EXIT=0",self.log.read_text())
        self.assertFalse(list(self.tmp.iterdir()))
    def test_failure_cleanup(self):
        self.mock("MAPDEBUG=FAIL",4)
        self.assertNotEqual(self.start(),0)
        self.assertIn("NATIVE_EXIT=4",self.log.read_text())
        self.assertNotIn("PROBE_RESULT=PASS",self.log.read_text())
        self.assertFalse(list(self.tmp.iterdir()))
    def test_zero_without_markers_is_failure(self):
        self.mock("DIRENT=PASS",0)
        self.assertNotEqual(self.start(),0)
        self.assertIn("ERROR=MISSING_MAPDEBUG=PASS",self.log.read_text())
    def test_old_log_preserved(self):
        self.mock(PASS,0)
        self.log.write_text("OLD")
        self.assertNotEqual(self.start(),0)
        self.assertEqual(self.log.read_text(),"OLD")
    def test_old_guard_preserved(self):
        self.mock(PASS,0)
        guard=self.tmp/"bmws_abi_probe.lock"
        guard.write_text("OLD")
        self.assertNotEqual(self.start(),0)
        self.assertEqual(guard.read_text(),"OLD")
        self.assertNotIn("NATIVE_START",self.log.read_text())
    def test_old_executable_preserved(self):
        self.mock(PASS,0)
        native=self.tmp/"bmws_abi_probe"
        native.write_text("OLD")
        self.assertNotEqual(self.start(),0)
        self.assertEqual(native.read_text(),"OLD")
    def test_missing_payload(self):
        self.assertNotEqual(self.start(),0)
        self.assertIn("ERROR=PAYLOAD",self.log.read_text())
if __name__=="__main__":unittest.main()
