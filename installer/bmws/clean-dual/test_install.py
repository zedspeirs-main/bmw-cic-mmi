import os, pathlib, tempfile, subprocess, unittest, zipfile, shutil
HERE=pathlib.Path(__file__).parent
CANDIDATE=pathlib.Path(os.environ.get("BMWS_CLEAN_TEST_ZIP",HERE/"candidate.zip"))
class Install(unittest.TestCase):
 def setUp(self):
  self.tmp=tempfile.TemporaryDirectory();self.root=pathlib.Path(self.tmp.name)
  self.hdd=self.root/"mnt/hbdebug";self.flash=self.root/"mnt/EFS_RO";self.reg=self.flash/"Hmi/data/ro/Plugins";self.usb=self.root/"usb";self.pkg=self.usb/"BMWSCLEAN";self.bin=self.root/"bin"
  for p in (self.hdd,self.reg,self.usb,self.bin,self.root/"mnt/hbuser",self.flash/"DSP/DM642"):p.mkdir(parents=True,exist_ok=True)
  with zipfile.ZipFile(CANDIDATE) as z:z.extractall(self.usb)
  (self.pkg/"ENTROPY.BIN").write_bytes(os.urandom(32))
  for d in ("AAP","CPL"): self.assertFalse((self.reg/d).exists())
  (self.reg/"A4AApp").mkdir(); (self.reg/"A4AApp/OEM").write_bytes(b"factory")
  self.stock=self.flash/"DSP/DM642/dvd_dm642.bin"
  with self.stock.open("wb") as f:f.truncate(2363004)
  self.back=self.hdd/"bmws-remove-1";(self.back/"aap/radio/bonds211").mkdir(parents=True);(self.back/"cpl/mfi").mkdir(parents=True)
  (self.back/"ID").write_text("BMWS_REMOVE_R1\n");(self.back/"PHASE").write_text("COMPLETE\n")
  for f in ("aap/hu.crt","aap/hu.key","cpl/mfi/certificate.p7b","cpl/mfi/identity.pk8"): (self.back/f).write_text("fixture private "+f)
  (self.back/"aap/radio/bonds211/old").write_text("old phone")
  for app,size in (("aap",2363004),("cpl",3448740)):
   p=self.pkg/f"hdd/{app}/dspload"
   p.write_text(f'#!/bin/sh\ncase "$1" in patch) [ -z "$PATCH_FAIL" ] || exit 1; truncate -s {size} "$2";; image|blob) exit 0;; *) exit 1;; esac\n')
  rows=[]
  for line in (self.pkg/"SIZES.TXT").read_text().splitlines():
   _,rel=line.split();rows.append(f"{(self.pkg/rel).stat().st_size} {rel}\n")
  (self.pkg/"SIZES.TXT").write_text("".join(rows))
  self.exe("mount",'case "$*" in *-ur*|*"-u -r"*) [ -z "$RO_FAIL" ] || exit 1;; esac; exit 0')
  self.exe("sync","exit 0");self.exe("sleep","exit 0")
  self.exe("pidin",'if [ "$1" = arg ]; then echo procnto; [ -z "$BUSY" ] || echo cicaalive; else echo HmiMain; echo libAppFramework.A.so; [ -z "$MAPPED" ] || echo AAPlugin.so; fi; exit 0')
  self.exe("df",f'''[ "$1" != -k ] || {{ [ -z "$NO_K" ] || exit 1; shift; }}
F="{self.flash}"; H="{self.hdd}"
FF=1466; HF=50000
[ -z "$NO_SPACE" ] || FF=1
[ -z "$HDD_LOW" ] || HF=123
case "$DF_MODE" in
 alias) HM="{self.root}/mnt/hbmedia";;
 parent|list) HM="{self.root}/mnt";;
 wrong) HM="$F";;
 usb) HM=/fs/usb0;;
 *) HM="$H";;
esac
HD=/dev/hdd
[ "$DF_MODE" != wrongdev ] || HD=/dev/flash
if [ "$1" = "$F" ]; then echo "/dev/flash 32768 31302 $FF 95% $F"; exit 0; fi
if [ "$1" = "$H" ]; then
 case "$DF_MODE" in list|unknown) exit 1;; multi) echo "/dev/other 60000 10000 50000 10% {self.root}/mnt/else";; esac
 [ "$DF_MODE" != malformed ] || {{ echo "garbage"; exit 0; }}
 echo "$HD 60000 10000 $HF 10% $HM"; exit 0
fi
[ -z "$1" ] || exit 1
echo "/dev/flash 32768 31302 $FF 95% $F"
case "$DF_MODE" in unknown|malformed) echo "/dev/other 60000 10000 50000 10% {self.root}/mnt/hbdebug-other";; *)
 echo "$HD 60000 10000 $HF 10% $HM";; esac
''')
  self.exe("cp",'case "$2" in *CPPlugin.manifest) [ -z "$FLASH_FAIL" ] || exit 1;; esac; exec /bin/cp "$@"')
  source=(HERE/"install.sh").read_text().replace("PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot",f"PATH={self.bin}:/usr/bin:/bin")
  source=source.replace("/mnt/",str(self.root)+"/mnt/").replace("/usr/DSP/",str(self.root)+"/usr/DSP/")
  self.script=self.root/"install.sh";self.script.write_text(source)
 def exe(self,name,body):
  p=self.bin/name;p.write_text("#!/bin/sh\n"+body+"\n");p.chmod(0o755)
 def tearDown(self): self.tmp.cleanup()
 def runmode(self,mode="INSTALL",**env):
  return subprocess.run(["bash",str(self.script),mode,str(self.usb)],env={**os.environ,**env},capture_output=True,text=True)
 def assert_clean(self):
  for p in (self.reg/"AAP",self.reg/"CPL",self.hdd/"aap",self.hdd/"cpl"):self.assertFalse(p.exists(),p)
  self.assertEqual((self.reg/"A4AApp/OEM").read_bytes(),b"factory")
  self.assertEqual(self.stock.stat().st_size,2363004)
  self.assertTrue((self.back/"aap/radio/bonds211/old").exists())
 def test_success(self):
  r=self.runmode();self.assertEqual(r.returncode,0,r.stdout+r.stderr);self.assertIn("INSTALL_RESULT=PASS",r.stdout)
  for d,n in (("AAP","AAPlugin"),("CPL","CPPlugin")):
   for s in ("so","xml","manifest"):self.assertTrue((self.reg/d/f"{n}.{s}").is_file())
  self.assertEqual((self.hdd/"aap/hu.key").read_bytes(),(self.back/"aap/hu.key").read_bytes())
  self.assertEqual(list((self.hdd/"aap/radio/bonds211").iterdir()),[])
  self.assertFalse((self.hdd/"aap/radio/ready211.on").exists())
  self.assertTrue((self.hdd/"aap/radio/autoconnect.off").exists())
  self.assertTrue((self.hdd/"cpl/autostart.off").exists())
  self.assertEqual((self.hdd/"bmws-clean-r1-1/PHASE").read_text(),"INSTALLED\n")
  self.assertNotEqual(self.runmode().returncode,0)
 def test_check(self):
  r=self.runmode("CHECK");self.assertEqual(r.returncode,0,r.stdout+r.stderr);self.assertIn("PREFLIGHT=PASS",r.stdout);self.assert_clean()
 def test_busy(self):
  r=self.runmode(BUSY="1");self.assertIn("HMI_NOT_CLEAN",r.stdout);self.assert_clean()
 def test_mapped(self):
  r=self.runmode(MAPPED="1");self.assertIn("HMI_NOT_CLEAN",r.stdout);self.assert_clean()
 def test_missing_credential(self):
  (self.back/"aap/hu.key").unlink();r=self.runmode();self.assertIn("REQUIRED_CREDENTIAL_PAIR_MISSING",r.stdout);self.assert_clean()
 def test_missing_seed(self):
  (self.pkg/"ENTROPY.BIN").unlink();r=self.runmode();self.assertIn("PREPARE_ENTROPY_REQUIRED",r.stdout);self.assert_clean()
 def test_corrupt_payload(self):
  (self.pkg/"flash/CPL/CPPlugin.so").write_bytes(b"bad");r=self.runmode();self.assertIn("ERROR=PAYLOAD",r.stdout);self.assert_clean()
 def test_wrong_dsp(self):
  self.stock.write_bytes(b"bad");r=self.runmode();self.assertIn("UNSUPPORTED_C1A_DSP",r.stdout);self.assertFalse((self.hdd/"aap").exists())
 def test_patch_rollback(self):
  r=self.runmode(PATCH_FAIL="1");self.assertNotEqual(r.returncode,0);self.assertIn("ROLLBACK=PASS",r.stdout);self.assert_clean()
  self.assertEqual(self.runmode().returncode,0)
 def test_flash_rollback(self):
  r=self.runmode(FLASH_FAIL="1");self.assertNotEqual(r.returncode,0);self.assertIn("ROLLBACK=PASS",r.stdout);self.assert_clean()
  self.assertEqual(self.runmode().returncode,0)
 def test_no_space(self):
  r=self.runmode(NO_SPACE="1");self.assertIn("FLASH_SPACE",r.stdout);self.assert_clean()
 def test_hdd_alias_single_query(self):
  r=self.runmode(DF_MODE="alias");self.assertEqual(r.returncode,0,r.stdout+r.stderr);self.assertIn("DF_K_PATH:/dev/hdd:",r.stdout)
 def test_hdd_parent_mount(self):
  r=self.runmode(DF_MODE="parent");self.assertEqual(r.returncode,0,r.stdout+r.stderr)
 def test_df_full_listing_fallback(self):
  r=self.runmode(DF_MODE="list");self.assertEqual(r.returncode,0,r.stdout+r.stderr);self.assertIn("DF_K_LIST:/dev/hdd:",r.stdout)
 def test_old_df_path(self):
  r=self.runmode(NO_K="1",DF_MODE="alias");self.assertEqual(r.returncode,0,r.stdout+r.stderr);self.assertIn("DF_PATH:/dev/hdd:",r.stdout)
 def test_multiple_rows(self):
  r=self.runmode(DF_MODE="multi");self.assertEqual(r.returncode,0,r.stdout+r.stderr)
 def test_hdd_low_space(self):
  r=self.runmode(HDD_LOW="1");self.assertIn("ERROR=HDD_SPACE",r.stdout);self.assertIn("HDD_REQUIRED_KB=24000",r.stdout);self.assert_clean()
 def test_unknown_hdd_mount(self):
  r=self.runmode(DF_MODE="unknown");self.assertIn("ERROR=HDD_SPACE_UNVERIFIED",r.stdout);self.assertIn("DF_BEGIN",r.stdout);self.assert_clean()
 def test_malformed_df(self):
  r=self.runmode(DF_MODE="malformed");self.assertIn("ERROR=HDD_SPACE_UNVERIFIED",r.stdout);self.assert_clean()
 def test_hdd_on_flash_mount(self):
  r=self.runmode(DF_MODE="wrong");self.assertIn("ERROR=HDD_MOUNT_UNEXPECTED",r.stdout);self.assert_clean()
 def test_hdd_on_usb(self):
  r=self.runmode(DF_MODE="usb");self.assertIn("ERROR=HDD_MOUNT_UNEXPECTED",r.stdout);self.assert_clean()
 def test_hdd_on_flash_device(self):
  r=self.runmode(DF_MODE="wrongdev");self.assertIn("ERROR=HDD_ON_FLASH",r.stdout);self.assert_clean()
 def test_existing_plugin(self):
  (self.reg/"AAP").mkdir();(self.reg/"AAP/keep").write_text("existing");r=self.runmode();self.assertIn("NOT_CLEAN",r.stdout);self.assertEqual((self.reg/"AAP/keep").read_text(),"existing")
 def test_no_wrong_archive_selection(self):
  p=self.hdd/"bmws-remove-2";p.mkdir();(p/"ID").write_text("BMWS_REMOVE_R1\n");(p/"PHASE").write_text("FLASH_REMOVED\n")
  r=self.runmode("CHECK");self.assertEqual(r.returncode,0,r.stdout+r.stderr);self.assertIn("AA_CREDENTIAL_SOURCE=BACKUP-1",r.stdout)
 def residual(self,app):
  p=self.hdd/app;p.mkdir();(p/"saved").write_bytes(b"old data");return p
 def test_residual_both_archived(self):
  self.residual("aap");self.residual("cpl")
  r=self.runmode();self.assertEqual(r.returncode,0,r.stdout+r.stderr)
  self.assertIn("INSTALLER_REV=R4",r.stdout)
  for app in ("aap","cpl"):
   self.assertEqual((self.hdd/f"bmws-clean-r1-1/residual-{app}/saved").read_bytes(),b"old data")
   self.assertFalse((self.hdd/app/"saved").exists())
 def test_residual_restored_on_patch_failure(self):
  self.residual("aap");self.residual("cpl")
  r=self.runmode(PATCH_FAIL="1");self.assertIn("ROLLBACK=PASS",r.stdout)
  for app in ("aap","cpl"):self.assertEqual((self.hdd/app/"saved").read_bytes(),b"old data")
  self.assertFalse((self.reg/"AAP").exists())
 def test_residual_busy_untouched(self):
  p=self.residual("aap");r=self.runmode(BUSY="1");self.assertIn("HMI_NOT_CLEAN",r.stdout)
  self.assertEqual((p/"saved").read_bytes(),b"old data")
 def test_residual_missing_credentials_untouched(self):
  p=self.residual("aap");(self.back/"cpl/mfi/identity.pk8").unlink()
  r=self.runmode();self.assertIn("CREDENTIAL_PAIR_MISSING=CP",r.stdout)
  self.assertEqual((p/"saved").read_bytes(),b"old data")
 def test_residual_symlink_refused(self):
  (self.hdd/"aap").symlink_to(self.back/"aap")
  r=self.runmode();self.assertIn("RESIDUAL_NOT_DIRECTORY",r.stdout)
  self.assertTrue((self.hdd/"aap").is_symlink())
 def test_check_residual_no_changes(self):
  p=self.residual("aap");r=self.runmode("CHECK")
  self.assertEqual(r.returncode,0,r.stdout+r.stderr)
  self.assertEqual((p/"saved").read_bytes(),b"old data")
 def fake_usb_cp(self):
  p=self.usb/"MFI";p.mkdir()
  (p/"certificate.p7b").write_bytes(b"fixture cert")
  (p/"identity.pk8").write_bytes(b"fixture identity")
 def test_user_exact_missing_cpl_backup(self):
  shutil.rmtree(self.back/"cpl");self.fake_usb_cp()
  r=self.runmode();self.assertEqual(r.returncode,0,r.stdout+r.stderr)
  self.assertIn("AA_CREDENTIAL_SOURCE=BACKUP-1",r.stdout)
  self.assertIn("CP_CREDENTIAL_SOURCE=USB",r.stdout)
  self.assertEqual((self.hdd/"cpl/mfi/identity.pk8").read_bytes(),b"fixture identity")
 def test_completely_fresh_both_usb(self):
  shutil.rmtree(self.back);self.fake_usb_cp()
  (self.usb/"AAHU.CRT").write_bytes(b"fixture AA cert")
  (self.usb/"AAHU.KEY").write_bytes(b"fixture AA key")
  r=self.runmode();self.assertEqual(r.returncode,0,r.stdout+r.stderr)
  self.assertIn("AA_CREDENTIAL_SOURCE=USB",r.stdout)
  self.assertIn("CP_CREDENTIAL_SOURCE=USB",r.stdout)
 def test_incomplete_usb_pair_refused(self):
  p=self.usb/"MFI";p.mkdir();(p/"certificate.p7b").write_bytes(b"fixture cert")
  r=self.runmode();self.assertIn("CREDENTIAL_USB_PAIR_INCOMPLETE=CP",r.stdout);self.assert_clean()
 def test_split_complete_archives(self):
  p=self.hdd/"bmws-remove-2";p.mkdir()
  (p/"ID").write_text("BMWS_REMOVE_R1\n");(p/"PHASE").write_text("COMPLETE\n")
  (self.back/"cpl").rename(p/"cpl")
  r=self.runmode();self.assertEqual(r.returncode,0,r.stdout+r.stderr)
  self.assertIn("AA_CREDENTIAL_SOURCE=BACKUP-1",r.stdout)
  self.assertIn("CP_CREDENTIAL_SOURCE=BACKUP-2",r.stdout)
if __name__=="__main__":unittest.main()

