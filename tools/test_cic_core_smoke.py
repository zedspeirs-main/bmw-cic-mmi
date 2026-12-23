"""Host tests for the USB smoke wrapper, not the QNX process ABI."""
from pathlib import Path
import subprocess
import tempfile
import unittest
from build_cic_core_smoke import cksum,ROOT

class Wrapper(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.p=Path(self.temp.name)
        self.usb=self.p/"usb";self.usb.mkdir()
        self.base=self.usb/"CICSMOKE";self.base.mkdir()
        self.tmp=self.p/"stage"
        (self.base/"START.TXT").write_text("CIC-MMI-CORE-SMOKE-v1\n")
        self.exe=self.base/"cic-core-smoke"
        self.exe.write_text("#!/bin/sh\necho fixture-native\nexit 0\n")
        self.dso=self.base/"libcic_protocol.experimental.so";self.dso.write_bytes(b"fixture")
        self.script=(ROOT/"tools/cic-probe/usb_core_smoke.sh").read_text().replace("USB=/fs/usb0",f'USB="{self.usb}"').replace('TMP="/tmp/cicmmi-smoke.$$"',f'TMP="{self.tmp}"').replace("@RUNNER_CKSUM@",cksum(self.exe)).replace("@DSO_CKSUM@",cksum(self.dso))
    def tearDown(self):
        self.temp.cleanup()
    def execute(self):
        return subprocess.run(["sh","-c",self.script],capture_output=True,timeout=20)
    def test_isolated_success(self):
        self.assertEqual(self.execute().returncode,0)
        self.assertFalse(self.tmp.exists())
        report=(self.base/"REPORT.TXT").read_text()
        self.assertIn("fixture-native",report)
        self.assertIn("NATIVE_RESULT=PASS",report)
        self.assertEqual((self.base/"DONE.TXT").read_text().strip(),"PASS")
        self.assertEqual(self.execute().returncode,0)
        self.assertEqual(report,(self.base/"REPORT.TXT").read_text())
    def test_corruption(self):
        self.dso.write_bytes(b"corrupted")
        self.assertEqual(self.execute().returncode,0)
        self.assertFalse(self.tmp.exists())
        report=(self.base/"REPORT.TXT").read_text()
        self.assertIn("USB_PAYLOAD_CHECK=FAIL",report)
        self.assertIn("NATIVE_RESULT=NOT_RUN",report)
        self.assertNotIn("fixture-native",report)
    def test_native_error(self):
        self.exe.write_text("#!/bin/sh\nexit 7\n")
        # Update fixture checksum as if the correctly packaged native program returns 7.
        old=self.script.split('verify "$BASE/cic-core-smoke" "')[1].split('"')[0]
        self.script=self.script.replace(old,cksum(self.exe))
        self.assertEqual(self.execute().returncode,0)
        self.assertIn("NATIVE_EXIT=7",(self.base/"REPORT.TXT").read_text())
        self.assertEqual((self.base/"DONE.TXT").read_text().strip(),"FAIL")
        self.assertFalse(self.tmp.exists())

if __name__=="__main__":unittest.main()
