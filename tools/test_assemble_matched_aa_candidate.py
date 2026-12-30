#!/usr/bin/env python3
"""Reject mixed revisions and corrupted candidates before packaging."""
import json
from pathlib import Path
import tempfile
import struct
import unittest
import zipfile

from assemble_matched_aa_candidate import assemble, sha, PHONE_EXPORTS, RADIO

COMMIT = "a" * 40


def elf(kind):
    data = bytearray(52)
    data[:7] = b"\x7fELF\x01\x01\x01"
    struct.pack_into("<HH", data, 16, kind, 42)
    struct.pack_into("<I", data, 36, 9)
    return bytes(data)


def report(data):
    return {"size": len(data), "sha256": sha(data)}


class AssembleTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.out = self.root / "review.zip"
        self.baseline = {"profile": "BMWS_CLEAN_R4", "files": {}}
        ds = elf(3)
        exe = elf(2)
        xml = b'<pluginApps><pluginApp text="Android Auto"><hmiStates><hmiState id="260"/><hmiState id="280"/></hmiStates></pluginApp></pluginApps>'
        self.component("aa-hmi",
                       {"AAPlugin.experimental.so": ds, "AAPlugin.xml": xml},
                       {**report(ds), "xml_sha256": sha(xml),
                        "phone_manager": True, "runtime_verified": False})
        self.component("aa-backend", {"libcicaa.experimental.so": ds},
                       {**report(ds), "phone_manager": True,
                        "target_runtime_verified": False,
                        "exports": sorted(PHONE_EXPORTS)})
        self.component("radio-processes", {n + ".experimental": exe for n in RADIO},
                       {"target_runtime_verified": False,
                        "programs": {n: report(exe) for n in RADIO}})

    def tearDown(self):
        self.temp.cleanup()

    def component(self, name, files, metadata):
        d = self.root / name
        d.mkdir()
        (d / "SOURCE-COMMIT.txt").write_text(COMMIT)
        (d / "abi-report.json").write_text(json.dumps({
            "status": "EXPERIMENTAL_NOT_FOR_DEPLOYMENT", **metadata}))
        for path, data in files.items():
            (d / path).write_bytes(data)

    def build(self):
        return assemble(self.root, self.out, COMMIT, self.baseline)

    def test_matched_review(self):
        plan = self.build()
        self.assertEqual(len(plan["files"]), 6)
        self.assertFalse(plan["target_runtime_verified"])
        with zipfile.ZipFile(self.out) as z:
            self.assertIsNone(z.testzip())
            self.assertNotIn("copie_scr.sh", z.namelist())
            self.assertNotIn("install.sh", z.namelist())
            for row in plan["files"]:
                self.assertEqual(sha(z.read(row["file"])), row["sha256"])
        with self.assertRaises(ValueError):
            self.build()

    def test_each_required_dynamic_api(self):
        path = self.root / "aa-backend/abi-report.json"
        original = json.loads(path.read_text())
        for sym in sorted(PHONE_EXPORTS):
            with self.subTest(symbol=sym):
                r = dict(original, exports=[x for x in original["exports"] if x != sym])
                path.write_text(json.dumps(r))
                with self.assertRaisesRegex(ValueError, "backend API missing: " + sym):
                    self.build()
                self.assertFalse(self.out.exists())

    def test_mixed_source(self):
        (self.root / "radio-processes/SOURCE-COMMIT.txt").write_text("b" * 40)
        with self.assertRaisesRegex(ValueError, "mixed source"):
            self.build()
        self.assertFalse(self.out.exists())

    def test_tampered_binary(self):
        (self.root / "aa-backend/libcicaa.experimental.so").write_bytes(b"bad")
        with self.assertRaisesRegex(ValueError, "digest mismatch"):
            self.build()

    def test_xml_mismatch(self):
        (self.root / "aa-hmi/AAPlugin.xml").write_bytes(b"<wrong/>")
        with self.assertRaisesRegex(ValueError, "XML digest"):
            self.build()

    def test_missing_radio(self):
        (self.root / "radio-processes/cic_radio_pair.experimental").unlink()
        with self.assertRaisesRegex(ValueError, "missing/unsafe"):
            self.build()

    def test_wrong_elf_despite_matching_hash(self):
        p = self.root / "aa-backend"
        wrong = elf(2)
        (p / "libcicaa.experimental.so").write_bytes(wrong)
        r = json.loads((p / "abi-report.json").read_text())
        r.update(report(wrong))
        (p / "abi-report.json").write_text(json.dumps(r))
        with self.assertRaisesRegex(ValueError, "wrong SH4"):
            self.build()


if __name__ == "__main__":
    unittest.main()
