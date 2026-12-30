import json
from pathlib import Path
import tempfile
import unittest
import zipfile

from assemble_matched_aa_candidate import sha
from prepare_r4_aa_upgrade import OLD, NEW, prepare
from test_assemble_matched_aa_candidate import elf, COMMIT


class PrepareTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        root = Path(self.temp.name)
        self.r4, self.review, self.out = (root / n for n in ("r4.zip", "review.zip", "out.zip"))
        self.baseline = {"profile": "BMWS_CLEAN_R4", "files": {}}
        with zipfile.ZipFile(self.r4, "w") as z:
            for target, path in OLD.items():
                data = target.encode()
                z.writestr("BMWSCLEAN/" + path, data)
                self.baseline["files"][target] = {"size": len(data), "sha256": sha(data)}
            z.writestr("MFI/identity.pk8", b"private sentinel")
            z.writestr("MFI/certificate.p7b", b"private sentinel")
            z.writestr("copie_scr.sh", b"unrelated")
        self.plan = {"status": "REVIEW_ONLY_NOT_FOR_INSTALLATION",
                     "target_runtime_verified": False, "source_commit": COMMIT,
                     "baseline": self.baseline, "files": []}
        self.review_files = {}
        for target, (name, kind) in NEW.items():
            data = elf(kind) if kind else b"<xml/>"
            self.review_files[name] = data
            self.plan["files"].append({"file": name, "planned_target": target,
                                       "sha256": sha(data), "size": len(data)})
        self.write_review()

    def write_review(self):
        with zipfile.ZipFile(self.review, "w") as z:
            z.writestr("PLAN.json", json.dumps(self.plan))
            for name, data in self.review_files.items():
                z.writestr(name, data)

    def build(self):
        return prepare(self.r4, self.review, self.out, COMMIT, self.baseline)

    def test_only_allowlisted_members(self):
        self.build()
        with zipfile.ZipFile(self.out) as z:
            self.assertEqual(len(z.namelist()), 18)
            self.assertFalse(any("MFI" in name or name.endswith(".sh") for name in z.namelist()))
            self.assertFalse(any(b"private sentinel" in z.read(name) for name in z.namelist()))

    def test_wrong_commit(self):
        self.plan["source_commit"] = "b" * 40
        self.write_review()
        with self.assertRaisesRegex(ValueError, "revision"):
            self.build()

    def test_changed_baseline(self):
        self.baseline["files"][next(iter(OLD))]["sha256"] = "0" * 64
        self.write_review()
        with self.assertRaisesRegex(ValueError, "baseline mismatch"):
            self.build()

    def test_target_injection(self):
        self.plan["files"][0]["planned_target"] = "/etc/passwd"
        self.write_review()
        with self.assertRaisesRegex(ValueError, "unexpected targets"):
            self.build()

    def test_tampering(self):
        self.review_files[next(iter(self.review_files))] = b"tampered"
        self.write_review()
        with self.assertRaisesRegex(ValueError, "digest mismatch"):
            self.build()


if __name__ == "__main__":
    unittest.main()
