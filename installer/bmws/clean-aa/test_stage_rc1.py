import os
from pathlib import Path
import tempfile
import unittest
from stage_rc1 import stage, digest

class StageTests(unittest.TestCase):
    def test_bad_zip_rejected_without_output(self):
        with tempfile.TemporaryDirectory() as d:
            base=Path(d)
            bad=base/"bad.zip"; bad.write_bytes(b"invalid")
            out=base/"out"
            with self.assertRaises(ValueError): stage(bad,out)
            self.assertFalse(out.exists())

    @unittest.skipUnless(os.environ.get("BMWS_RC1_ZIP"),"RC1 ZIP not provided")
    def test_real_rc1(self):
        with tempfile.TemporaryDirectory() as d:
            out=Path(d)/"out"
            report=stage(Path(os.environ["BMWS_RC1_ZIP"]),out)
            for path,sha in report["files"].items():
                self.assertEqual(digest((out/path).read_bytes()),sha)
            self.assertTrue((out/"hdd/aap/radio/bonds211").is_dir())
            self.assertFalse(list((out/"hdd/aap/radio/bonds211").iterdir()))
            for path in ["hdd/aap/hu.key","hdd/aap/hu.crt","hdd/aap/radio/entropy.bin",
                         "hdd/aap/radio/ready211.on","hdd/aap/autoconnect.on","copie_scr.sh"]:
                self.assertFalse((out/path).exists())
            with self.assertRaises(ValueError):
                stage(Path(os.environ["BMWS_RC1_ZIP"]),out)
