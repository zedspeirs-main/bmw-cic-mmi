"""Simulated QNX filesystem/process boundary; never runs against vehicle paths."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[1] / "installer/upgrade-r4-aa.sh"
HMI = ("AAPlugin.so", "AAPlugin.xml")
OLD_RADIO = ("libcicaa.launch214.so", "cic_radio_provider212",
             "cic_radio_supervisor212", "cic_radio_pair_ui213")
RADIO = ("libcicaa.launch32.so", "cic_radio_provider32",
         "cic_radio_supervisor32", "cic_radio_pair_ui32")


class Upgrade(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.flash = self.root / "flash"
        self.hdd = self.root / "hdd"
        reg = self.flash / "Hmi/data/ro/Plugins"
        self.aa, self.cp = reg / "AAP", reg / "CPL"
        self.radio = self.hdd / "aap/radio"
        self.usb = self.root / "usb"
        self.pkg = self.usb / "BMWSUP"
        self.tx = self.hdd / "bmws-aa-r4-32"
        self.bin = self.root / "bin"
        for d in (self.aa, self.cp, self.radio, self.pkg / "old",
                  self.pkg / "new", self.bin):
            d.mkdir(parents=True)
        for directory, files in ((self.aa, ("AAPlugin.manifest", *HMI)),
                                 (self.cp, ("CPPlugin.manifest", "CPPlugin.so", "CPPlugin.xml")),
                                 (self.radio, OLD_RADIO)):
            for f in files:
                data = ("old-" + f).encode()
                (directory / f).write_bytes(data)
                (self.pkg / "old" / f).write_bytes(data)
        (self.hdd / "cpl").mkdir()
        for src, dst in (("CPPlugin.hdd.xml", "CPPlugin.xml"), ("libcicplay.so", "libcicplay.so")):
            data = ("old-" + src).encode()
            (self.hdd / "cpl" / dst).write_bytes(data)
            (self.pkg / "old" / src).write_bytes(data)
        for f in (*HMI, *RADIO):
            (self.pkg / "new" / f).write_bytes(("new-" + f).encode())
        (self.pkg / "ID").write_text("BMWS_R4_AA32\n")
        (self.pkg / "SOURCE-COMMIT.txt").write_text("a" * 40 + "\n")
        self.sentinels = [self.radio / "bonds211", self.radio / "auto.on",
                          self.hdd / "cpl/config", self.hdd / "cpl/mfi/identity.pk8"]
        for f in self.sentinels:
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_bytes(b"untouched")
        self.mock("pidin", """if [ "$1" = -p ]; then
echo 'HmiMain libAppFramework.A.so'
[ ! -f "$TEST_ROOT/loaded" ] || echo AAPlugin.so
else
echo procnto
[ ! -f "$TEST_ROOT/busy" ] || echo cic_radio_provider212
fi
exit 0
""")
        for cmd in ("mount", "sync", "sleep"):
            self.mock(cmd, "exit 0\n")
        self.mock("df", """free=100000
[ ! -f "$TEST_ROOT/nospace" ] || free=1
case "$*" in
*flash*) echo "/dev/fs0p3 32768 30000 $free 91% $TEST_ROOT/flash";;
*) echo "/dev/hd0 200000 100000 $free 50% $TEST_ROOT/hdd";;
esac
""")
        self.mock("mv", """case "$*" in
*AAPlugin.so.bmws32-new*)
 if [ -f "$TEST_ROOT/fail" ]; then rm "$TEST_ROOT/fail"; exit 1; fi;;
esac
exec /bin/mv "$@"
""")
        script = SCRIPT.read_text()
        script = script.replace("FLASH=/mnt/EFS_RO", f"FLASH={self.flash}")
        script = script.replace("HDD=/mnt/hbdebug", f"HDD={self.hdd}")
        script = "\n".join(f"PATH={self.bin}:/usr/bin:/bin" if line.startswith("PATH=")
                           else line for line in script.splitlines())
        self.script = self.root / "run.sh"
        self.script.write_text(script + "\n")

    def mock(self, name, body):
        path = self.bin / name
        path.write_text("#!/bin/sh\n" + body)
        path.chmod(0o755)

    def invoke(self, mode, expect=0):
        result = subprocess.run(["/bin/sh", str(self.script), mode, str(self.usb)],
                                env={**os.environ, "TEST_ROOT": str(self.root)},
                                capture_output=True, text=True, timeout=10)
        self.assertEqual(result.returncode, expect, result.stdout + result.stderr)
        return result.stdout

    def assert_baseline(self):
        for f in self.sentinels:
            self.assertEqual(f.read_bytes(), b"untouched")
        for d, files in ((self.cp, ("CPPlugin.manifest", "CPPlugin.so", "CPPlugin.xml")),
                         (self.radio, OLD_RADIO)):
            for f in files:
                self.assertEqual((d / f).read_bytes(), (self.pkg / "old" / f).read_bytes())

        for src, dst in (("CPPlugin.hdd.xml", "CPPlugin.xml"), ("libcicplay.so", "libcicplay.so")):
            self.assertEqual((self.hdd / "cpl" / dst).read_bytes(), (self.pkg / "old" / src).read_bytes())

    def test_cp_live_menu_changed(self):
        for relative in ("CPPlugin.xml", "libcicplay.so"):
            with self.subTest(file=relative):
                path = self.hdd / "cpl" / relative
                original = path.read_bytes()
                path.write_bytes(b"unknown")
                self.assertIn("BASELINE_MISMATCH", self.invoke("INSTALL", 1))
                self.assertTrue((self.aa / "AAPlugin.manifest").exists())
                path.write_bytes(original)

    def test_cp_flash_changed_after_phase1(self):
        self.invoke("INSTALL")
        (self.cp / "CPPlugin.xml").write_bytes(b"unknown")
        self.assertIn("CP_BASELINE_CHANGED", self.invoke("INSTALL", 1))
        self.assertEqual((self.aa / "AAPlugin.so").read_bytes(), (self.pkg / "old" / "AAPlugin.so").read_bytes())

    def test_check_read_only(self):
        self.assertIn("PREFLIGHT=PASS", self.invoke("CHECK"))
        self.assertFalse(self.tx.exists())
        self.assertTrue((self.aa / "AAPlugin.manifest").exists())

    def test_upgrade_rollback(self):
        self.assertIn("REBOOT_READY=YES", self.invoke("INSTALL"))
        self.assertFalse((self.aa / "AAPlugin.manifest").exists())
        (self.root / "loaded").touch()
        self.assertIn("AA_STILL_LOADED", self.invoke("INSTALL", 1))
        (self.root / "loaded").unlink()
        self.assertIn("INSTALL_RESULT=PASS", self.invoke("INSTALL"))
        self.assertIn("ALREADY_INSTALLED=YES", self.invoke("INSTALL"))
        for d, files in ((self.aa, HMI), (self.radio, RADIO)):
            for f in files:
                self.assertEqual((d / f).read_bytes(), (self.pkg / "new" / f).read_bytes())
        self.assert_baseline()
        self.assertIn("ROLLBACK_PHASE1=PASS", self.invoke("ROLLBACK"))
        # INSTALL must honor the persisted rollback intent after reboot.
        self.assertIn("ROLLBACK=PASS", self.invoke("INSTALL"))
        self.assertIn("ALREADY_ROLLED_BACK=YES", self.invoke("ROLLBACK"))
        for f in HMI:
            self.assertEqual((self.aa / f).read_bytes(), (self.pkg / "old" / f).read_bytes())
        self.assert_baseline()

    def test_baseline_mismatch(self):
        (self.aa / HMI[0]).write_bytes(b"unknown")
        self.assertIn("BASELINE_MISMATCH", self.invoke("INSTALL", 1))
        self.assertFalse(self.tx.exists())

    def test_busy(self):
        (self.root / "busy").touch()
        self.assertIn("PROJECTION_BUSY", self.invoke("INSTALL", 1))
        self.assertFalse(self.tx.exists())

    def test_collision(self):
        (self.radio / RADIO[0]).write_bytes(b"unknown")
        self.assertIn("PAYLOAD_OR_COLLISION", self.invoke("INSTALL", 1))
        self.assertFalse(self.tx.exists())

    def test_space_guard(self):
        (self.root / "nospace").touch()
        self.assertIn("INSUFFICIENT_OR_UNVERIFIED_SPACE", self.invoke("INSTALL", 1))
        self.assertFalse(self.tx.exists())
        self.assertTrue((self.aa / "AAPlugin.manifest").exists())

    def test_empty_payload(self):
        (self.pkg / "new" / HMI[0]).write_bytes(b"")
        self.assertIn("PAYLOAD_OR_COLLISION", self.invoke("INSTALL", 1))

    def test_failed_publish(self):
        self.invoke("INSTALL")
        (self.root / "fail").touch()
        self.assertIn("ROLLBACK=PASS", self.invoke("INSTALL", 1))
        self.assertIn("ALREADY_ROLLED_BACK=YES", self.invoke("ROLLBACK"))
        self.assertTrue((self.aa / "AAPlugin.manifest").exists())
        self.assert_baseline()

    def test_recover_published(self):
        self.invoke("INSTALL")
        self.invoke("INSTALL")
        (self.tx / "PHASE").write_text("SWITCHING\n")
        (self.root / "loaded").touch()
        self.assertIn("ALREADY_INSTALLED=YES", self.invoke("INSTALL"))
        self.assert_baseline()

    def test_refuse_unknown_hmi(self):
        self.invoke("INSTALL")
        (self.aa / HMI[0]).write_bytes(b"unknown")
        self.assertIn("ROLLBACK=DEFERRED", self.invoke("INSTALL", 1))
        self.assertEqual((self.aa / HMI[0]).read_bytes(), b"unknown")
        self.assertFalse((self.aa / "AAPlugin.manifest").exists())


if __name__ == "__main__":
    unittest.main()
