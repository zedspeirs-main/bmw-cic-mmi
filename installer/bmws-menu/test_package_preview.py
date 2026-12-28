import subprocess
import tempfile
import unittest
from pathlib import Path
from package_preview import readonly_alpha,collect_payload

# Structural fixture: the original input is separately pinned by RC1 SHA256.
FIXTURE=b'''#!/bin/sh
MODE="$1"
USB="$2"
PKG="$USB/CICMMI216"
RW=0
STAGING=0
flash_rw() { echo MUST_NOT_RUN; }
[ -d "$PKG" ] && [ ! -L "$PKG" ] || die "MISSING_PATH"
if [ "$MODE" = CHECK ]; then say "PREFLIGHT=PASS"; exit 0; fi
flash_rw
'''
class ReadonlyPackageTests(unittest.TestCase):
    def test_strips_transaction_and_rejects_install(self):
        payload=readonly_alpha(FIXTURE)
        self.assertNotIn(b"flash_rw",payload)
        self.assertNotIn(b"MUST_NOT_RUN",payload)
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            (root/"CICMMI216").mkdir()
            script=root/"alpha.sh"
            script.write_bytes(payload)
            for mode in ("INSTALL","ROLLBACK"):
                p=subprocess.run(["sh",str(script),mode,d],capture_output=True,text=True)
                self.assertEqual(p.returncode,1)
                self.assertIn("ERROR=READONLY_CHECK_ONLY",p.stdout)
            p=subprocess.run(["sh",str(script),"CHECK",d],capture_output=True,text=True)
            self.assertEqual(p.returncode,0)
            self.assertIn("PREFLIGHT=PASS",p.stdout)
    def test_rejects_unknown_script(self):
        with self.assertRaises(ValueError):readonly_alpha(b"#!/bin/sh\nexit 0\n")
    def test_rejects_changed_archive(self):
        with tempfile.TemporaryDirectory() as d:
            f=Path(d)/"rc1.zip";f.write_bytes(b"not the RC1")
            with self.assertRaises(ValueError):collect_payload(f)

if __name__=="__main__":unittest.main()
