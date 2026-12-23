"""Host tests for the exact decoded USB diagnostic script."""
import hashlib
from pathlib import Path
import subprocess
import tempfile
import unittest
import zipfile

from build_cic_usb_diagnostic import build,transform,ROOT

class Diagnostic(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.p=Path(self.temp.name)
        self.usb=self.p/"usb";self.usb.mkdir()
        self.target=self.p/"target";self.target.mkdir()
        self.archive=self.p/"diagnostic.zip"
        build(self.archive)
        with zipfile.ZipFile(self.archive) as z:
            self.script=transform(z.read("copie_scr.sh")).decode()
            self.assertEqual(self.script,(ROOT/"tools/cic-probe/usb_inventory.sh").read_text())
            z.extractall(self.usb)
        self.script=self.script.replace("USB=/fs/usb0",f'USB="{self.usb}"').replace("SYSROOT=",f'SYSROOT="{self.target}"')
        self.base=self.usb/"CICDIAG"
    def tearDown(self):
        self.temp.cleanup()
    def put(self,name,data):
        x=self.target/name;x.parent.mkdir(parents=True,exist_ok=True);x.write_bytes(data)
    def execute(self,script=None):
        return subprocess.run(["sh","-c",script or self.script],capture_output=True,timeout=20)
    def snapshot(self):
        return {str(x.relative_to(self.target)):hashlib.sha256(x.read_bytes()).hexdigest()
                for x in self.target.rglob("*") if x.is_file()}
    def test_inventory_and_private_allowlist(self):
        self.put("usr/lib/libc.so.2",b"fixture libc")
        self.put("mnt/hbdebug/aap/libcicaa.so",b"fixture aa")
        self.put("mnt/hbdebug/aap/hu.key",b"SECRET")
        self.put("mnt/EFS_RO/Hmi/data/ro/Plugins/AAP/AAPlugin.so",b"fixture plugin")
        before=self.snapshot()
        self.assertEqual(self.execute().returncode,0)
        self.assertEqual(before,self.snapshot())
        self.assertEqual((self.base/"DONE.TXT").read_text().strip(),"RESULT-1")
        files=self.base/"RESULT-1/FILES"
        self.assertEqual({x.name for x in files.iterdir()},
                         {"usr-lib-libc.so.2","aap-libcicaa.so","flash-AAPlugin.so"})
        self.assertEqual((files/"usr-lib-libc.so.2").read_bytes(),b"fixture libc")
        report=(self.base/"RESULT-1/REPORT.TXT").read_text()
        self.assertIn("COPIED_COUNT=3",report)
        self.assertIn("PROBE_EXECUTED=NO",report)
        self.assertIn("CIC-MMI-DIAG-1 END",report)
        self.assertEqual(self.execute().returncode,0)
        self.assertFalse((self.base/"RESULT-2").exists())
    def test_wrong_marker(self):
        (self.base/"START.TXT").write_text("WRONG")
        self.assertEqual(self.execute().returncode,0)
        self.assertFalse((self.base/"RESULT-1").exists())
    def test_failed_copy(self):
        self.put("usr/lib/libc.so.2",b"fixture")
        script=self.script.replace("if cp ", "if false ")
        self.assertEqual(self.execute(script).returncode,4)
        self.assertFalse((self.base/"DONE.TXT").exists())
        self.assertIn("COPY_FAILED",(self.base/"RESULT-1/REPORT.TXT").read_text())
        self.assertFalse((self.base/"RUN.LCK").exists())
        self.assertEqual(self.execute().returncode,0)
        self.assertEqual((self.base/"DONE.TXT").read_text().strip(),"RESULT-2")
    def test_oversize(self):
        x=self.target/"usr/lib/libc.so.2";x.parent.mkdir(parents=True)
        with x.open("wb") as f:f.truncate(33554433)
        self.assertEqual(self.execute().returncode,4)
        self.assertIn("SIZE_LIMIT",(self.base/"RESULT-1/REPORT.TXT").read_text())
        self.assertEqual(list((self.base/"RESULT-1/FILES").iterdir()),[])

if __name__=="__main__":
    unittest.main()
