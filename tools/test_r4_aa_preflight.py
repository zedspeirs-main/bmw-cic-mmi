"""Host simulation verifies no target writes and one-shot USB capture."""
from pathlib import Path
import tempfile
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "installer/r4-aa-preflight.sh"
PROVIDERS = ("libc.so.2", "libsocket.so.2", "libusbdi.so.2",
             "libAppFramework.A.so", "libCoreFramework.A.so", "libecpp-ne.so.4")


class Preflight(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.usb = self.root / "usb"
        self.flash = self.root / "flash"
        self.hdd = self.root / "hdd"
        self.libs = self.root / "libs"
        self.bin = self.root / "bin"
        for d in (self.usb / "BMWSUP/old", self.usb / "BMWSUP/new", self.libs, self.bin):
            d.mkdir(parents=True)
        self.pkg = self.usb / "BMWSUP"
        (self.pkg / "ID").write_text("BMWS_R4_AA32\n")
        (self.pkg / "SOURCE-COMMIT.txt").write_text("a"*40+"\n")
        for group, files in (
            (self.flash / "Hmi/data/ro/Plugins/AAP", ("AAPlugin.manifest", "AAPlugin.so", "AAPlugin.xml")),
            (self.flash / "Hmi/data/ro/Plugins/CPL", ("CPPlugin.manifest", "CPPlugin.so", "CPPlugin.xml")),
            (self.hdd / "aap/radio", ("libcicaa.launch214.so", "cic_radio_provider212", "cic_radio_supervisor212", "cic_radio_pair_ui213")),
            (self.hdd / "cpl", ("CPPlugin.xml", "libcicplay.so")),
        ):
            group.mkdir(parents=True)
            for name in files:
                ref = "CPPlugin.hdd.xml" if group == self.hdd / "cpl" and name == "CPPlugin.xml" else name
                data = ref.encode()
                (group / name).write_bytes(data)
                (self.pkg / "old" / ref).write_bytes(data)
        for f in PROVIDERS:
            (self.libs / f).write_bytes(f.encode())
        for cmd in ("df", "pidin", "sync"):
            f = self.bin / cmd
            f.write_text("#!/bin/sh\nexit 0\n")
            f.chmod(0o755)
        script = SCRIPT.read_text().replace("FLASH=/mnt/EFS_RO", f"FLASH={self.flash}").replace(
            "HDD=/mnt/hbdebug", f"HDD={self.hdd}")
        lines = []
        for line in script.splitlines():
            if line.startswith("PATH="):
                line = f"PATH={self.bin}:/usr/bin:/bin"
            if line.strip().startswith("for D in /lib"):
                line = f'    for D in "{self.libs}"; do'
            lines.append(line)
        self.run = self.root / "run.sh"
        self.run.write_text("\n".join(lines)+"\n")

    def snapshot(self):
        return {str(p): p.read_bytes() for d in (self.flash, self.hdd, self.libs)
                for p in d.rglob("*") if p.is_file()}

    def invoke(self, exitcode):
        before = self.snapshot()
        proc = subprocess.run(["sh", str(self.run), str(self.usb)], capture_output=True, text=True)
        self.assertEqual(proc.returncode, exitcode, proc.stdout+proc.stderr)
        self.assertEqual(before, self.snapshot())
        return proc.stdout

    def test_success_and_one_shot(self):
        self.assertIn("PROVIDER_CAPTURE=PASS", self.invoke(0))
        for name in PROVIDERS:
            self.assertEqual((self.usb/"ABIOUT"/name).read_bytes(), name.encode())
        self.assertIn("ABIOUT_ALREADY_EXISTS", self.invoke(3))

    def test_missing_provider(self):
        (self.libs / "libsocket.so.2").unlink()
        self.assertIn("PROVIDER_MISSING=libsocket.so.2", self.invoke(1))

    def test_modified_baseline_still_captures(self):
        (self.flash/"Hmi/data/ro/Plugins/AAP/AAPlugin.xml").write_bytes(b"edited")
        output = self.invoke(1)
        self.assertIn("R4_BASELINE=FAIL", output)
        self.assertIn("PROVIDER_CAPTURE=PASS", output)


if __name__ == "__main__":
    unittest.main()
