import pathlib, subprocess, tempfile, shlex, unittest
SCRIPT=pathlib.Path(__file__).with_name("alpha.sh").read_text()
class Installer(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup)
        self.root=pathlib.Path(self.tmp.name);self.usb=self.root/"usb";self.pkg=self.usb/"CICMMI22"
        self.base=self.pkg/"BASE";self.old=self.pkg/"BASE10";self.prev=self.pkg/"BASE20";self.broken=self.pkg/"BASE21";self.next=self.pkg/"NEXT";self.back=self.pkg/"BACKUP"
        self.hdd=self.root/"mnt/hbdebug/aap";self.target=self.root/"mnt/EFS_RO/Hmi/data/ro/Plugins/AAP"
        self.radio=self.hdd/"radio"
        for d in (self.base,self.old,self.prev,self.broken,self.next,self.back,self.hdd,self.target,self.root/"tmp",self.pkg/"RADIO/firmware"):
            d.mkdir(parents=True)
        for f in ("AAPlugin.so","AAPlugin.xml"):
            for d in (self.base,self.old,self.prev,self.broken,self.next):
                (d/f).write_text(d.name+f)
            (self.target/f).write_bytes((self.base/f).read_bytes())
        for f in ("libcicaa.so","cicaalive","dspload"):
            (self.hdd/f).write_text(f);(self.base/f).write_text(f)
        (self.hdd/"dvd_dm642_aa.bin").write_text("dsp")
        (self.base/"AAPlugin.manifest").write_text("manifest")
        (self.target/"AAPlugin.manifest").write_text("manifest")
        (self.pkg/"ALPHA.ID").write_text("TEST21")
        (self.pkg/"RADIO.ID").write_text("TEST")
        for f in ("libcicaa.pairui.so","cic_radio_provider","cic_radio_supervisor","cic_radio_pair_ui","pair21.sh","firmware/rtl8821c_config.bin","firmware/rtl8821c_fw.bin","firmware/rtw8821c_fw.bin"):
            (self.pkg/"RADIO"/f).write_text("#!/bin/sh\nexit 2\n")
        (self.pkg/"cic-loader").write_text("#!/bin/sh\necho LOADER_RESULT=PASS\nexit 0\n")
    def run_mode(self,mode,extra=""):
        s=SCRIPT.replace('ROOT=""','ROOT='+shlex.quote(str(self.root))+'\nmount() { echo MOCK_MOUNT "$@"; return 0; }\n'+extra).replace("flush() { sync; }","flush() { return 0; }")
        return subprocess.run(["sh","-c",s,"alpha.sh",mode,str(self.usb)],capture_output=True,text=True)
    def verify(self,base):
        for f in ("AAPlugin.so","AAPlugin.xml"):self.assertEqual((self.target/f).read_bytes(),(base/f).read_bytes())
        for f in ("libcicaa.so","cicaalive","dspload"):self.assertEqual((self.hdd/f).read_bytes(),(self.base/f).read_bytes())
    def seed(self): (self.pkg/"SEED.BIN").write_bytes(bytes(range(32)))
    def pass_mode(self,mode):
        r=self.run_mode(mode);self.assertEqual(r.returncode,0,r.stdout+r.stderr);return r.stdout
    def test_legacy_install_and_rollback(self):
        self.assertIn("LEGACY_FALLBACK",self.pass_mode("INSTALL"));self.verify(self.next)
        self.pass_mode("ROLLBACK");self.verify(self.base)
    def test_old_alpha(self):
        for f in ("AAPlugin.so","AAPlugin.xml"):(self.target/f).write_bytes((self.old/f).read_bytes())
        self.pass_mode("INSTALL");self.verify(self.next);self.pass_mode("ROLLBACK");self.verify(self.old)
    def test_native_install_disable(self):
        self.seed();self.assertIn("NATIVE_BACKEND=ENABLED",self.pass_mode("INSTALL"));self.verify(self.next)
        self.assertTrue((self.radio/"backend21.on").is_file());self.assertFalse((self.radio/"ready.on").exists())
        self.assertFalse((self.pkg/"SEED.BIN").exists());self.assertEqual((self.radio/"entropy.bin").stat().st_mode&0o777,0o600)
        self.pass_mode("LEGACY");self.assertFalse((self.radio/"backend21.on").exists())
        self.assertTrue((self.radio/"entropy.bin").exists());self.verify(self.next)
        self.pass_mode("NATIVE");self.assertTrue((self.radio/"backend21.on").exists())
        self.pass_mode("ROLLBACK");self.verify(self.base);self.assertFalse((self.radio/"backend21.on").exists())
    def test_loader_fail_legacy(self):
        self.seed();(self.pkg/"cic-loader").write_text("#!/bin/sh\nexit 7\n")
        self.assertIn("NATIVE_PREFLIGHT=FAIL_LEGACY_RETAINED",self.pass_mode("INSTALL"))
        self.assertFalse((self.radio/"backend21.on").exists());self.verify(self.next)
    def test_unknown_radio(self):
        self.seed();self.radio.mkdir();(self.radio/"existing").write_text("keep")
        self.assertIn("LEGACY_FALLBACK",self.pass_mode("INSTALL"))
        self.assertEqual(list(self.radio.iterdir()),[self.radio/"existing"])
    def test_refuse_wrong_base(self):
        (self.target/"AAPlugin.so").write_text("alien")
        r=self.run_mode("INSTALL");self.assertNotEqual(r.returncode,0);self.assertNotIn("MOCK_MOUNT",r.stdout)
    def test_emergency_rollback(self):
        self.seed()
        extra='mv() { if [ "$3" = '+shlex.quote(str(self.target/"AAPlugin.xml"))+' ] && [ ! -e '+shlex.quote(str(self.root/"fail"))+' ]; then touch '+shlex.quote(str(self.root/"fail"))+'; return 1; fi; command mv "$@"; }'
        r=self.run_mode("INSTALL",extra);self.assertNotEqual(r.returncode,0,r.stdout+r.stderr)
        self.assertIn("EMERGENCY_ROLLBACK=PASS",r.stdout);self.verify(self.base);self.assertFalse((self.radio/"backend21.on").exists())
    def test_upgrade_20_preserves_seed_bond_and_legacy_marker(self):
        for f in ("AAPlugin.so","AAPlugin.xml"):(self.target/f).write_bytes((self.prev/f).read_bytes())
        self.radio.mkdir();(self.radio/"ALPHA.ID").write_text("TEST")
        (self.radio/"entropy.bin").write_bytes(b"x"*32);(self.radio/"entropy.bin").chmod(0o600);(self.radio/"backend.on").touch()
        (self.radio/"ready.on").touch()
        (self.radio/"bonds").mkdir();(self.radio/"bonds/bt_bonds.txt").write_text("existing bond")
        (self.radio/"libcicaa.experimental.so").write_text("old native")
        self.assertIn("NATIVE_BACKEND=ENABLED",self.pass_mode("INSTALL"));self.verify(self.next)
        self.pass_mode("ROLLBACK");self.verify(self.prev)
        self.assertFalse((self.radio/"backend21.on").exists())
        self.assertTrue((self.radio/"backend.on").exists())
        self.assertTrue((self.radio/"ready.on").exists())
        self.assertEqual((self.radio/"entropy.bin").read_bytes(),b"x"*32)
        self.assertEqual((self.radio/"bonds/bt_bonds.txt").read_text(),"existing bond")
        self.assertEqual((self.radio/"libcicaa.experimental.so").read_text(),"old native")
    def test_direct_broken_21_repair_and_rollback(self):
        for f in ("AAPlugin.so","AAPlugin.xml"):(self.target/f).write_bytes((self.broken/f).read_bytes())
        backup=self.usb/"CICMMI21/BACKUP";backup.mkdir(parents=True)
        for f in ("AAPlugin.so","AAPlugin.xml"):(backup/f).write_bytes((self.old/f).read_bytes())
        self.radio.mkdir();(self.radio/"ALPHA.ID").write_text("TEST")
        (self.radio/"entropy.bin").write_bytes(b"x"*32);(self.radio/"entropy.bin").chmod(0o600)
        (self.radio/"backend21.on").write_text("ENABLED\n")
        self.assertIn("NATIVE_BACKEND=ENABLED",self.pass_mode("INSTALL"));self.verify(self.next)
        self.pass_mode("ROLLBACK");self.verify(self.old)
        self.assertFalse((self.radio/"backend21.on").exists())
    def test_direct_repair_refuses_missing_old_backup(self):
        for f in ("AAPlugin.so","AAPlugin.xml"):(self.target/f).write_bytes((self.broken/f).read_bytes())
        r=self.run_mode("INSTALL");self.assertNotEqual(r.returncode,0);self.assertIn("ROLLBACK_21_FIRST",r.stdout)
    def test_invalid_seed(self):
        (self.pkg/"SEED.BIN").write_text("short")
        self.assertIn("LEGACY_FALLBACK",self.pass_mode("INSTALL"));self.assertFalse((self.radio/"backend21.on").exists())
if __name__=="__main__":unittest.main()
