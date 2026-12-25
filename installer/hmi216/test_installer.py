#!/usr/bin/env python3
"""Host transaction harness; no real /mnt or mount calls."""
import shutil
import subprocess
import tempfile
from pathlib import Path
import unittest

SCRIPT = Path(__file__).with_name("alpha.sh").read_text()
class Installer(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.usb = self.root/"usb"
        self.pkg = self.usb/"CICMMI216"
        self.flash = self.root/"flash"
        self.target = self.flash/"Hmi/data/ro/Plugins/AAP"
        self.hdd = self.root/"hdd"
        self.radio = self.hdd/"radio"
        self.bin = self.root/"bin"
        self.bin.mkdir()
        self.write(self.bin/"mount", b'#!/bin/sh\necho "$*" >> "'+str(self.root/"mount.log").encode()+b'"\nexit 0\n')
        (self.bin/"mount").chmod(0o755)
        self.write(self.pkg/"BASE215/AAPlugin.so", b"old")
        self.write(self.pkg/"NEXT/AAPlugin.so", b"new")
        self.write(self.pkg/"BACKUP/README.TXT", b"backup")
        for f in ("AAPlugin.xml", "AAPlugin.manifest"):
            self.write(self.pkg/"BASE215"/f, f.encode())
            self.write(self.target/f, f.encode())
        self.write(self.target/"AAPlugin.so", b"old")
        for f in ("libcicaa.so","cicaalive","dspload"):
            self.write(self.pkg/"RUNTIME"/f, f.encode())
            self.write(self.hdd/f, f.encode())
        self.write(self.hdd/"dvd_dm642_aa.bin", b"dsp")
        self.script = self.root/"alpha.sh"
        self.script.write_text(SCRIPT.replace(
            "PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot",
            "PATH="+str(self.bin)+":/usr/bin:/bin").replace(
            "FLASH=/mnt/EFS_RO","FLASH="+str(self.flash)).replace(
            "HDD=/mnt/hbdebug/aap","HDD="+str(self.hdd)).replace(
            "/mnt/hbuser/",str(self.root)+"/hbuser/"))
    def write(self, p, data):
        p.parent.mkdir(parents=True,exist_ok=True)
        p.write_bytes(data)
    def run_mode(self, mode, rc=0):
        r=subprocess.run(["sh",str(self.script),mode,str(self.usb)],capture_output=True,text=True)
        self.assertEqual(r.returncode,rc,r.stdout+r.stderr)
        return r.stdout
    def live(self):
        return (self.target/"AAPlugin.so").read_bytes()
    def test_install_rollback(self):
        self.assertIn("PREFLIGHT=PASS",self.run_mode("CHECK"))
        self.assertFalse((self.root/"mount.log").exists())
        self.assertIn("INSTALL_RESULT=PASS",self.run_mode("INSTALL"))
        self.assertEqual(self.live(),b"new")
        self.assertEqual((self.pkg/"BACKUP/AAPlugin.so").read_bytes(),b"old")
        self.assertIn("NO_CHANGE=YES",self.run_mode("INSTALL"))
        (self.pkg/"BACKUP/AAPlugin.so").unlink()
        self.assertIn("ROLLBACK_RESULT=PASS",self.run_mode("ROLLBACK"))
        self.assertEqual(self.live(),b"old")
    def test_unknown(self):
        self.write(self.target/"AAPlugin.so",b"unknown")
        self.assertIn("UNKNOWN_HMI",self.run_mode("INSTALL",1))
        self.assertFalse((self.root/"mount.log").exists())
    def test_conflict(self):
        self.write(self.pkg/"BACKUP/AAPlugin.so",b"conflicting")
        self.assertIn("BACKUP_CONFLICT",self.run_mode("INSTALL",1))
        self.assertEqual(self.live(),b"old")
    def test_radio_preserved(self):
        self.write(self.radio/"backend21.on",b"ENABLED\n")
        for f in ("ALPHA.ID","libcicaa.launch214.so","cic_radio_provider212","cic_radio_supervisor212",
                  "cic_radio_pair_ui213","pair21.sh","firmware/rtl8821c_config.bin",
                  "firmware/rtl8821c_fw.bin","firmware/rtw8821c_fw.bin"):
            self.write(self.radio/f,f.encode())
            self.write(self.pkg/"RADIO"/f,f.encode())
        self.write(self.radio/"entropy.bin",b"private")
        self.write(self.radio/"bonds211/bt_bonds.txt",b"private bond")
        before={p.relative_to(self.radio):p.read_bytes() for p in self.radio.rglob("*") if p.is_file()}
        self.assertIn("RADIO214=UNCHANGED",self.run_mode("INSTALL"))
        self.run_mode("ROLLBACK")
        after={p.relative_to(self.radio):p.read_bytes() for p in self.radio.rglob("*") if p.is_file()}
        self.assertEqual(before,after)
    def test_bad_radio(self):
        self.write(self.radio/"backend21.on",b"ENABLED\n")
        self.assertIn("RADIO_MISMATCH",self.run_mode("INSTALL",1))
        self.assertFalse((self.root/"mount.log").exists())
    def test_stale(self):
        self.write(self.target/".AAPlugin.so.cicmmi216.new",b"partial")
        self.assertIn("STALE_STAGE",self.run_mode("INSTALL",1))
        self.assertIn("ROLLBACK_RESULT=PASS",self.run_mode("ROLLBACK"))
        self.assertFalse((self.target/".AAPlugin.so.cicmmi216.new").exists())
    def test_failed_rename(self):
        # Fail the first rename (after staging), allow emergency restore.
        counter=self.root/"mv.fail"
        self.write(self.bin/"mv",b'#!/bin/sh\nif [ ! -e "'+str(counter).encode()+b'" ]; then touch "'+str(counter).encode()+b'"; exit 1; fi\nexec /bin/mv "$@"\n')
        (self.bin/"mv").chmod(0o755)
        self.assertIn("EMERGENCY_ROLLBACK=PASS",self.run_mode("INSTALL",1))
        self.assertEqual(self.live(),b"old")
        self.assertFalse((self.target/".AAPlugin.so.cicmmi216.new").exists())
if __name__=="__main__":
    unittest.main()
