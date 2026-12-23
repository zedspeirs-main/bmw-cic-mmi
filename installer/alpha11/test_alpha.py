"""Host filesystem simulation only; never mounts or touches an actual CIC."""
import pathlib
import shlex
import subprocess
import tempfile
import unittest

SCRIPT = pathlib.Path(__file__).with_name("alpha.sh").read_text()


class AlphaTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = pathlib.Path(self.temp.name)
        self.usb = self.root / "usb"
        self.pkg = self.usb / "CICMMI11"
        self.base = self.pkg / "BASE"
        self.next = self.pkg / "NEXT"
        self.back = self.pkg / "BACKUP"
        self.target = self.root / "mnt/EFS_RO/Hmi/data/ro/Plugins/AAP"
        self.hdd = self.root / "mnt/hbdebug/aap"
        for d in (self.base,self.next,self.back,self.target,self.hdd):
            d.mkdir(parents=True)
        for f in ("AAPlugin.so","AAPlugin.xml","AAPlugin.manifest"):
            data = ("base-"+f).encode()
            (self.base/f).write_bytes(data)
            (self.target/f).write_bytes(data)
        for f in ("AAPlugin.so","AAPlugin.xml"):
            (self.next/f).write_bytes(("alpha-"+f).encode())
        for f in ("libcicaa.so","cicaalive","dspload"):
            data = ("runtime-"+f).encode()
            (self.base/f).write_bytes(data)
            (self.hdd/f).write_bytes(data)
        (self.hdd/"dvd_dm642_aa.bin").write_bytes(b"dsp")

    def run_mode(self, mode, extra=""):
        script = SCRIPT.replace('ROOT=""',f'ROOT={shlex.quote(str(self.root))}\nmount() {{ echo MOCK_MOUNT "$@"; return 0; }}\n{extra}')
        script = script.replace("flush() { sync; }","flush() { return 0; }")
        return subprocess.run(["sh","-c",script,"alpha.sh",mode,str(self.usb)],capture_output=True,text=True)

    def verify(self, source):
        for f in ("AAPlugin.so","AAPlugin.xml"):
            self.assertEqual((self.target/f).read_bytes(),(source/f).read_bytes())
        self.assertEqual((self.target/"AAPlugin.manifest").read_bytes(),(self.base/"AAPlugin.manifest").read_bytes())
        for f in ("libcicaa.so","cicaalive","dspload"):
            self.assertEqual((self.hdd/f).read_bytes(),(self.base/f).read_bytes())

    def test_check_read_only(self):
        r=self.run_mode("CHECK")
        self.assertEqual(r.returncode,0,r.stdout+r.stderr)
        self.assertIn("PREFLIGHT=PASS",r.stdout)
        self.assertNotIn("MOCK_MOUNT",r.stdout)
        self.verify(self.base)

    def test_install_rollback(self):
        r=self.run_mode("INSTALL")
        self.assertEqual(r.returncode,0,r.stdout+r.stderr)
        self.assertIn("INSTALL_RESULT=PASS",r.stdout)
        self.verify(self.next)
        r=self.run_mode("ROLLBACK")
        self.assertEqual(r.returncode,0,r.stdout+r.stderr)
        self.assertIn("ROLLBACK_RESULT=PASS",r.stdout)
        self.verify(self.base)

    def test_wrong_backend_refused(self):
        (self.hdd/"libcicaa.so").write_bytes(b"other")
        r=self.run_mode("INSTALL")
        self.assertNotEqual(r.returncode,0)
        self.assertNotIn("MOCK_MOUNT",r.stdout)
        self.assertIn("BASELINE_RUNTIME_MISMATCH",r.stdout)

    def test_partial_commit_restores(self):
        # Fail second atomic rename once, but permit restoration.
        extra='mv() { if [ "$3" = "'+str(self.target/'AAPlugin.xml')+'" ] && [ ! -e "'+str(self.root/'failonce')+'" ]; then touch "'+str(self.root/'failonce')+'"; return 1; fi; command mv "$@"; }'
        r=self.run_mode("INSTALL",extra)
        self.assertNotEqual(r.returncode,0)
        self.assertIn("EMERGENCY_ROLLBACK=PASS",r.stdout)
        self.verify(self.base)

    def test_alternate_hmi_refused(self):
        alt=self.root/"mnt/hbuser/f30/ro/Plugins/AAP"
        alt.mkdir(parents=True)
        (alt/"AAPlugin.xml").write_text("alternate")
        r=self.run_mode("INSTALL")
        self.assertNotEqual(r.returncode,0)
        self.assertNotIn("MOCK_MOUNT",r.stdout)

    def test_missing_file_recovery(self):
        self.assertEqual(self.run_mode("INSTALL").returncode,0)
        (self.target/"AAPlugin.xml").unlink()
        (self.target/".AAPlugin.xml.cicmmi.new").write_text("partial")
        r=self.run_mode("ROLLBACK")
        self.assertEqual(r.returncode,0,r.stdout+r.stderr)
        self.verify(self.base)

if __name__ == "__main__":
    unittest.main()
