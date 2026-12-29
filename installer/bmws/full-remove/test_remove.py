import os, pathlib, tempfile, subprocess, unittest
HERE=pathlib.Path(__file__).parent
class Removal(unittest.TestCase):
 def setUp(self):
  self.t=tempfile.TemporaryDirectory(); self.root=pathlib.Path(self.t.name)
  self.hdd=self.root/'mnt/hbdebug'; self.reg=self.root/'mnt/EFS_RO/Hmi/data/ro/Plugins'; self.usb=self.root/'usb'; self.pkg=self.usb/'BMWSREMOVE'; self.bin=self.root/'bin'
  for p in (self.hdd,self.reg,self.pkg,self.bin,self.root/'mnt/hbuser'): p.mkdir(parents=True,exist_ok=True)
  for kind,name in [('AAP','AAPlugin'),('CPL','CPPlugin')]:
   p=self.reg/kind;p.mkdir(); (p/(name+'.manifest')).write_text(f'<plugin><name>{name}</name></plugin>\n'); (p/(name+'.so')).write_bytes(b'ELF'+kind.encode()); (p/(name+'.xml')).write_text('descriptor')
  for kind in ['A4AApp','CFW','R00','PIM','TerminalUIApp']:
   p=self.reg/kind;p.mkdir();(p/'OEM').write_text('untouched')
  (self.hdd/'aap/radio').mkdir(parents=True);(self.hdd/'aap/autoconnect.on').write_text('enabled');(self.hdd/'aap/radio/bond').write_text('private AA')
  (self.hdd/'cpl/mfi').mkdir(parents=True); (self.hdd/'cpl/mfi/identity.pk8').write_text('private CP');(self.hdd/'cpl/autostart.off').write_text('old off')
  (self.hdd/'cicfw').mkdir();(self.hdd/'cicfw/runtime.so').write_text('untouched')
  self.execfile('mount','exit 0');self.execfile('sleep','exit 0'); self.execfile('sync','exit 0');self.execfile('pidin','if [ "$1" = arg ]; then echo procnto; [ -z "$BUSY" ] || echo cicaalive; else echo HmiMain; echo libAppFramework.A.so; [ -z "$MAPPED" ] || echo AAPlugin.so; [ -z "$CP_MAPPED" ] || echo CPPlugin.so; fi; exit 0')
  source=(HERE/'remove.sh').read_text();source=source.replace('PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot',f'PATH={self.bin}:/usr/bin:/bin');source=source.replace('/mnt/',str(self.root)+'/mnt/').replace('/usr/DSP/',str(self.root)+'/usr/DSP/')
  self.script=self.root/'remove.sh';self.script.write_text(source)
 def execfile(self,name,body):
  p=self.bin/name;p.write_text('#!/bin/sh\n'+body+'\n');p.chmod(0o755)
 def tearDown(self): self.t.cleanup()
 def runmode(self,mode,**env):
  return subprocess.run(['bash',str(self.script),mode,str(self.usb)],env={**os.environ,**env},capture_output=True,text=True)
 def original(self):
  self.assertTrue((self.reg/'AAP/AAPlugin.so').is_file());self.assertTrue((self.reg/'CPL/CPPlugin.so').is_file());self.assertTrue((self.hdd/'aap/radio/bond').is_file())
 def success1(self):
  r=self.runmode('REMOVE'); self.assertEqual(r.returncode,0,r.stdout+r.stderr); self.assertIn('REMOVE_PHASE1=PASS',r.stdout); self.assertFalse((self.reg/'AAP').exists());self.assertFalse((self.reg/'CPL').exists());self.assertTrue((self.hdd/'aap/radio/bond').exists())
 def test_full_remove_and_archive(self):
  self.success1(); r=self.runmode('CLEANUP');self.assertEqual(r.returncode,0,r.stdout+r.stderr);self.assertIn('REMOVE_RESULT=PASS',r.stdout)
  b=self.hdd/'bmws-remove-1';self.assertFalse((self.hdd/'aap').exists());self.assertFalse((self.hdd/'cpl').exists());self.assertEqual((b/'aap/radio/bond').read_text(),'private AA');self.assertEqual((b/'cpl/mfi/identity.pk8').read_text(),'private CP');self.assertEqual((b/'aap/autoconnect.on').read_text(),'enabled');self.assertFalse((b/'aap/radio/autoconnect.off').exists());self.assertEqual((b/'cpl/autostart.off').read_text(),'old off');self.assertEqual((b/'flash-AAP/AAPlugin.so').read_bytes(),b'ELFAAP')
  for k in ['A4AApp','CFW','R00','PIM','TerminalUIApp']: self.assertEqual((self.reg/k/'OEM').read_text(),'untouched')
  self.assertEqual((self.hdd/'cicfw/runtime.so').read_text(),'untouched');self.assertEqual(self.runmode('CLEANUP').returncode,0)
 def test_busy_refuse_restore_auto(self):
  r=self.runmode('REMOVE',BUSY='1');self.assertNotEqual(r.returncode,0);self.assertIn('PROJECTION_BUSY',r.stdout);self.original();self.assertTrue((self.hdd/'aap/autoconnect.on').exists());self.assertFalse((self.hdd/'aap/radio/autoconnect.off').exists())
 def test_unknown_flash_refused(self):
  (self.reg/'AAP/other.so').write_text('foreign');r=self.runmode('REMOVE');self.assertNotEqual(r.returncode,0);self.assertIn('UNEXPECTED_FLASH_ENTRY',r.stdout);self.original()
 def test_symlink_refused(self):
  (self.reg/'CPL/CPPlugin.xml').unlink();(self.reg/'CPL/CPPlugin.xml').symlink_to(self.reg/'CFW/OEM');r=self.runmode('REMOVE');self.assertNotEqual(r.returncode,0);self.original()
 def test_not_rebooted(self):
  self.success1();r=self.runmode('CLEANUP',MAPPED='1');self.assertNotEqual(r.returncode,0);self.assertTrue((self.hdd/'aap').exists());self.assertTrue((self.hdd/'cpl').exists());self.assertEqual(self.runmode('CLEANUP').returncode,0)
 def test_cp_still_mapped(self):
  self.success1();r=self.runmode('CLEANUP',CP_MAPPED='1');self.assertNotEqual(r.returncode,0);self.assertTrue((self.hdd/'cpl').exists())
 def test_flash_failure_restores(self):
  self.execfile('rm','case "$*" in *CPL/CPPlugin.so*) exit 1;; esac; exec /bin/rm "$@"');r=self.runmode('REMOVE');self.assertNotEqual(r.returncode,0);self.assertIn('EMERGENCY_FLASH_RESTORE=PASS',r.stdout);self.original()
 def test_backup_failure(self):
  self.execfile('cp','exit 1');r=self.runmode('REMOVE');self.assertNotEqual(r.returncode,0);self.original()
 def test_partial_archive_resume(self):
  self.success1(); b=self.hdd/'bmws-remove-1';(self.hdd/'aap').rename(b/'aap');r=self.runmode('CLEANUP');self.assertEqual(r.returncode,0,r.stdout+r.stderr);self.assertFalse((self.hdd/'cpl').exists());self.assertTrue((b/'aap/autoconnect.on').exists())
 def test_dsp_link_refused(self):
  self.success1();p=self.root/'mnt/EFS_RO/DSP/DM642';p.mkdir(parents=True);(p/'dvd_dm642.bin').symlink_to(self.hdd/'aap/dvd_dm642_aa.bin');r=self.runmode('CLEANUP');self.assertNotEqual(r.returncode,0);self.assertIn('DSP_LINK_STILL_ACTIVE',r.stdout);self.assertTrue((self.hdd/'aap').exists())
 def test_alternate_registry_refused(self):
  (self.root/'mnt/hbuser/user/ro/Plugins/AAP').mkdir(parents=True);r=self.runmode('REMOVE');self.assertNotEqual(r.returncode,0);self.assertIn('ALTERNATE_PLUGIN_REGISTRY',r.stdout);self.original()
if __name__=='__main__': unittest.main()
