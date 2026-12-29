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
class Hook(unittest.TestCase):
    def setUp(self):
        self.d=tempfile.TemporaryDirectory()
        self.addCleanup(self.d.cleanup)
        self.root=Path(self.d.name)
        self.pay=self.root/"BMWSPROBE"
        self.pay.mkdir()
        (self.pay/"PROBE.ID").write_text("BMWS_MENU_ABI_PROBE_V2\n")
        (self.root/"MMIMODE.TXT").write_text("PROBE\n")
        (self.root/"CICBOOT.TXT").write_text("PENDING\n")
        # Linux fixture replaces only the missing target shell. The real
        # mount-discovery, logging and one-shot logic is executed unchanged.
        self.hook=self.root/"hook.sh"
        self.hook.write_text((HERE/"probe-wrapper.sh").read_text().replace("/bin/ksh ","/bin/sh "))
        (self.pay/"run-probe.sh").write_text("echo CHILD_STARTED; exit 4\n")
    def start(self):
        return subprocess.run(["sh",str(self.hook)],cwd="/tmp",capture_output=True,timeout=10).returncode
    def test_child_failure_is_visible(self):
        self.assertEqual(self.start(),4)
        log=(self.root/"CICBOOT.TXT").read_text()
        self.assertIn("RUNNING=ABI_PROBE_R2",log)
        self.assertIn("CHILD_STARTED",log)
        self.assertIn("WRAPPER_EXIT=4",log)
        self.assertEqual((self.root/"MMIMODE.TXT").read_text(),"DONE\n")
        self.assertNotEqual(self.start(),0)
        self.assertEqual((self.root/"CICBOOT.TXT").read_text(),log)
    def test_wrong_marker_does_not_run(self):
        (self.pay/"PROBE.ID").write_text("OLD\n")
        self.assertNotEqual(self.start(),0)
        self.assertEqual((self.root/"CICBOOT.TXT").read_text(),"PENDING\n")
if __name__=="__main__":unittest.main()
