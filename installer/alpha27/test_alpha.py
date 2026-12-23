import pathlib, subprocess, tempfile, shlex, unittest, shutil
SCRIPT=pathlib.Path(__file__).with_name("alpha.sh").read_text()
class Installer(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup)
        self.root=pathlib.Path(self.tmp.name);self.usb=self.root/"usb";self.pkg=self.usb/"CICMMI27"
        self.base=self.pkg/"BASE";self.old=self.pkg/"BASE10";self.prev=self.pkg/"BASE20";self.broken=self.pkg/"BASE21";self.old22=self.pkg/"BASE22";self.old24=self.pkg/"BASE24";self.old25=self.pkg/"BASE25";self.old26=self.pkg/"BASE26";self.next=self.pkg/"NEXT";self.back=self.pkg/"BACKUP"
        self.hdd=self.root/"mnt/hbdebug/aap";self.target=self.root/"mnt/EFS_RO/Hmi/data/ro/Plugins/AAP"
        self.radio=self.hdd/"radio"
        for d in (self.base,self.old,self.prev,self.broken,self.old22,self.old24,self.old25,self.old26,self.next,self.back,self.hdd,self.target,self.root/"tmp",self.pkg/"RADIO/firmware"):
            d.mkdir(parents=True)
        for f in ("AAPlugin.so","AAPlugin.xml"):
            for d in (self.base,self.old,self.prev,self.broken,self.old22,self.old24,self.old25,self.old26,self.next):
                (d/f).write_text(d.name+f)
            (self.target/f).write_bytes((self.base/f).read_bytes())
        for f in ("libcicaa.so","cicaalive","dspload"):
            (self.hdd/f).write_text(f);(self.base/f).write_text(f)
        (self.hdd/"dvd_dm642_aa.bin").write_text("dsp")
        (self.base/"AAPlugin.manifest").write_text("manifest")
        (self.target/"AAPlugin.manifest").write_text("manifest")
        (self.pkg/"ALPHA.ID").write_text("TEST21")
        (self.pkg/"RADIO.ID").write_text("TEST")
        for f in ("libcicaa.launch27.so","cic_radio_provider27","cic_radio_supervisor27","cic_radio_pair_ui","pair21.sh","firmware/rtl8821c_config.bin","firmware/rtl8821c_fw.bin","firmware/rtw8821c_fw.bin"):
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
    def test_direct_broken_21_repair_and_rollback_no_backup(self):
        for f in ("AAPlugin.so","AAPlugin.xml"):(self.target/f).write_bytes((self.broken/f).read_bytes())
        shutil.rmtree(self.back)
        self.radio.mkdir();(self.radio/"ALPHA.ID").write_text("TEST")
        (self.radio/"entropy.bin").write_bytes(b"x"*32);(self.radio/"entropy.bin").chmod(0o600)
        (self.radio/"backend21.on").write_text("ENABLED\n")
        out=self.pass_mode("INSTALL")
        self.assertIn("BACKUP_SOURCE=BUNDLED_BASE10",out);self.assertIn("NATIVE_BACKEND=ENABLED",out);self.verify(self.next)
        self.pass_mode("ROLLBACK");self.verify(self.old)
        self.assertFalse((self.radio/"backend21.on").exists())
    def test_fresh_usb_rollback_from_22(self):
        for f in ("AAPlugin.so","AAPlugin.xml"):(self.target/f).write_bytes((self.next/f).read_bytes())
        shutil.rmtree(self.back)
        self.assertIn("BACKUP_SOURCE=BUNDLED_BASE10",self.pass_mode("ROLLBACK"));self.verify(self.old)
    def test_fresh_usb_reinstall_from_22(self):
        for f in ("AAPlugin.so","AAPlugin.xml"):(self.target/f).write_bytes((self.next/f).read_bytes())
        shutil.rmtree(self.back)
        self.assertIn("BACKUP_SOURCE=BUNDLED_BASE10",self.pass_mode("INSTALL"));self.verify(self.next)
    def test_conflicting_backup_is_not_overwritten(self):
        for f in ("AAPlugin.so","AAPlugin.xml"):(self.target/f).write_bytes((self.broken/f).read_bytes())
        (self.back/"AAPlugin.so").write_text("unknown")
        r=self.run_mode("INSTALL");self.assertNotEqual(r.returncode,0);self.assertIn("BACKUP_CONFLICT",r.stdout)
        self.assertNotIn("MOCK_MOUNT",r.stdout);self.verify(self.broken)
        self.assertEqual((self.back/"AAPlugin.so").read_text(),"unknown")
    def test_fresh_rollback_from_broken_21(self):
        for f in ("AAPlugin.so","AAPlugin.xml"):(self.target/f).write_bytes((self.broken/f).read_bytes())
        self.assertIn("BACKUP_SOURCE=BUNDLED_BASE10",self.pass_mode("ROLLBACK"));self.verify(self.old)
    def test_update_from_23_without_backup_keeps_bond(self):
        for f in ("AAPlugin.so","AAPlugin.xml"):(self.target/f).write_bytes((self.old22/f).read_bytes())
        shutil.rmtree(self.back)
        self.radio.mkdir();(self.radio/"ALPHA.ID").write_text("TEST")
        (self.radio/"entropy.bin").write_bytes(b"x"*32);(self.radio/"entropy.bin").chmod(0o600)
        (self.radio/"backend21.on").write_text("ENABLED\n")
        (self.radio/"ready.on").touch()
        (self.radio/"bonds").mkdir();(self.radio/"bonds/bt_bonds.txt").write_text("private bond")
        self.assertIn("BACKUP_SOURCE=BUNDLED_BASE10",self.pass_mode("INSTALL"));self.verify(self.next)
        self.assertTrue((self.radio/"ready.on").exists())
        self.assertEqual((self.radio/"bonds/bt_bonds.txt").read_text(),"private bond")
    def test_update_from_24_preserves_old_backend_and_pairing(self):
        for f in ("AAPlugin.so","AAPlugin.xml"):(self.target/f).write_bytes((self.old24/f).read_bytes())
        self.radio.mkdir();(self.radio/"ALPHA.ID").write_text("TEST")
        (self.radio/"entropy.bin").write_bytes(b"x"*32);(self.radio/"entropy.bin").chmod(0o600)
        (self.radio/"backend21.on").write_text("ENABLED\n")
        (self.radio/"ready.on").touch()
        (self.radio/"bonds").mkdir();(self.radio/"bonds/bt_bonds.txt").write_text("private bond")
        (self.radio/"libcicaa.pairui.so").write_text("old backend")
        self.assertIn("NATIVE_BACKEND=ENABLED",self.pass_mode("INSTALL"));self.verify(self.next)
        self.assertEqual((self.radio/"libcicaa.pairui.so").read_text(),"old backend")
        self.assertTrue((self.radio/"libcicaa.launch27.so").exists())
        self.assertTrue((self.radio/"ready.on").exists())
        self.assertEqual((self.radio/"bonds/bt_bonds.txt").read_text(),"private bond")
    def test_update_from_25_preserves_old_backend_and_pairing(self):
        for f in ("AAPlugin.so","AAPlugin.xml"):(self.target/f).write_bytes((self.old25/f).read_bytes())
        self.radio.mkdir();(self.radio/"ALPHA.ID").write_text("TEST")
        (self.radio/"entropy.bin").write_bytes(b"x"*32);(self.radio/"entropy.bin").chmod(0o600)
        (self.radio/"backend21.on").write_text("ENABLED\n")
        (self.radio/"ready.on").touch()
        (self.radio/"bonds").mkdir();(self.radio/"bonds/bt_bonds.txt").write_text("private bond")
        (self.radio/"libcicaa.launch25.so").write_text("old backend")
        self.assertIn("NATIVE_BACKEND=ENABLED",self.pass_mode("INSTALL"));self.verify(self.next)
        self.assertEqual((self.radio/"libcicaa.launch25.so").read_text(),"old backend")
        self.assertTrue((self.radio/"libcicaa.launch27.so").exists())
        self.assertTrue((self.radio/"ready.on").exists())
        self.assertEqual((self.radio/"bonds/bt_bonds.txt").read_text(),"private bond")
    def test_update_from_26_preserves_old_backend_and_pairing(self):
        for f in ("AAPlugin.so","AAPlugin.xml"):(self.target/f).write_bytes((self.old26/f).read_bytes())
        self.radio.mkdir();(self.radio/"ALPHA.ID").write_text("TEST")
        (self.radio/"entropy.bin").write_bytes(b"x"*32);(self.radio/"entropy.bin").chmod(0o600)
        (self.radio/"backend21.on").write_text("ENABLED\n")
        (self.radio/"ready.on").touch()
        (self.radio/"bonds").mkdir();(self.radio/"bonds/bt_bonds.txt").write_text("private bond")
        (self.radio/"libcicaa.launch26.so").write_text("old backend")
        self.assertIn("NATIVE_BACKEND=ENABLED",self.pass_mode("INSTALL"));self.verify(self.next)
        self.assertEqual((self.radio/"libcicaa.launch26.so").read_text(),"old backend")
        self.assertTrue((self.radio/"libcicaa.launch27.so").exists())
        self.assertTrue((self.radio/"ready.on").exists())
        self.assertEqual((self.radio/"bonds/bt_bonds.txt").read_text(),"private bond")
    def test_logs_status_only(self):
        (self.hdd/"logs").mkdir()
        (self.hdd/"logs/cicaa.log").write_text("[  0.01] STATUS Starting wireless radio...\n[  0.02] RESULT Wireless bootstrap failed (3)\nSECRET PASSPHRASE\n")
        out=self.pass_mode("LOGS")
        self.assertIn("STATUS Starting wireless radio...",out);self.assertIn("RESULT Wireless bootstrap failed (3)",out)
        self.assertNotIn("SECRET",out);self.assertNotIn("MOCK_MOUNT",out)
    def test_invalid_seed(self):
        (self.pkg/"SEED.BIN").write_text("short")
        self.assertIn("LEGACY_FALLBACK",self.pass_mode("INSTALL"));self.assertFalse((self.radio/"backend21.on").exists())
class Launcher(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup)
        self.usb=pathlib.Path(self.tmp.name);self.pkg=self.usb/"CICMMI27";self.pkg.mkdir()
        (self.pkg/"ALPHA.ID").write_text("CICMMI-0.2.7-ALPHA\n")
        self.reboot=self.usb/"reboot";self.reboot.write_text("#!/bin/sh\ncat "+shlex.quote(str(self.usb/"MMIMODE.TXT"))+" > "+shlex.quote(str(self.usb/"reboot.called"))+"\n");self.reboot.chmod(0o755)
        self.launcher=self.usb/"launcher.sh"
        s=pathlib.Path(__file__).with_name("launcher.sh").read_text().replace("/bin/ksh","/bin/sh").replace("/mnt/hbdebug/aap/dspload",str(self.reboot))
        s=s.replace(" . /fs/usb0 /fs/usb1 /fs/usb2 /mnt/usb0 /mnt/usb1 /fs/umass0 /fs/umass1 /mnt/umass0 /mnt/umass1","")
        self.launcher.write_text(s)
    def run_launcher(self,mode,rc=0):
        (self.usb/"MMIMODE.TXT").write_text(mode+"\n")
        (self.pkg/"alpha.sh").write_text("echo ALPHA_EXIT="+str(rc)+"\nexit "+str(rc)+"\n")
        return subprocess.run(["sh",str(self.launcher)],capture_output=True,text=True)
    def test_reboot_only_after_success_and_done(self):
        self.assertEqual(self.run_launcher("INSTALL").returncode,0)
        self.assertEqual((self.usb/"reboot.called").read_text(),"DONE\n")
        log=(self.usb/"CICBOOT.TXT").read_text()
        self.assertLess(log.index("WRAPPER_EXIT=0"),log.index("AUTO_REBOOT=REQUESTED"))
        (self.usb/"reboot.called").unlink()
        subprocess.run(["sh",str(self.launcher)],capture_output=True)
        self.assertFalse((self.usb/"reboot.called").exists())
    def test_failed_install_no_reboot(self):
        self.assertEqual(self.run_launcher("INSTALL",1).returncode,1)
        self.assertFalse((self.usb/"reboot.called").exists())
    def test_logs_check_no_reboot(self):
        for mode in ("CHECK","LOGS"):
            self.assertEqual(self.run_launcher(mode).returncode,0)
            self.assertFalse((self.usb/"reboot.called").exists())
    def test_rollback_reboots(self):
        self.assertEqual(self.run_launcher("ROLLBACK").returncode,0)
        self.assertTrue((self.usb/"reboot.called").exists())
if __name__=="__main__":unittest.main()
