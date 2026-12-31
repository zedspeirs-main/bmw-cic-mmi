import os, pathlib, tempfile, subprocess, zipfile, sys
with tempfile.TemporaryDirectory() as td:
    r=pathlib.Path(td)
    with zipfile.ZipFile(sys.argv[1]) as z: z.extractall(r/'usb')
    ref=r/'usb/MENUFIX'
    aa=r/'flash/AAP'; cp=r/'flash/CPL'; ah=r/'hdd/aap'; ch=r/'hdd/cpl'
    for d in (aa,cp,ah/'radio',ch,r/'bin'): d.mkdir(parents=True)
    for n,d in [('AA-216.so',aa/'AAPlugin.so'),('AA.manifest',aa/'AAPlugin.manifest'),('AA-NEW.xml',aa/'AAPlugin.xml'),('CPPlugin.so',cp/'CPPlugin.so'),('CPPlugin.manifest',cp/'CPPlugin.manifest'),('CP-OLD.xml',ch/'CPPlugin.xml'),('OWNER',ch/'bmws.owner')]: d.write_bytes((ref/n).read_bytes())
    for p in (ah/'radio/autoconnect.off',ch/'autostart.off'): p.touch()
    for n,b in [('pidin','echo procnto'),('sleep',':'),('sync',':')]:
        p=r/'bin'/n;p.write_text('#!/bin/sh\n'+b+'\n');p.chmod(0o755)
    s=(ref/'install.sh').read_text()
    for a,b in [('/mnt/EFS_RO/Hmi/data/ro/Plugins/AAP',aa),('/mnt/EFS_RO/Hmi/data/ro/Plugins/CPL',cp),('/mnt/hbdebug/aap',ah),('/mnt/hbdebug/cpl',ch),('PATH=/bin:',f'PATH={r}/bin:/bin:')]: s=s.replace(a,str(b))
    p=r/'install.sh';p.write_text(s)
    def run(mode,expected,marker):
        out=subprocess.run(['bash',str(p),mode,str(r/'usb')],capture_output=True,text=True)
        assert out.returncode==expected,(out.stdout,out.stderr)
        assert marker in out.stdout,out.stdout
    run('INSTALL',0,'CP_MENU_XML=NEW')
    assert (ch/'CPPlugin.xml').read_bytes()==(ref/'CP-NEW.xml').read_bytes()
    run('INSTALL',0,'MENU_XML_ALREADY_SET=YES')
    run('ROLLBACK',0,'CP_MENU_XML=OLD')
    assert (ch/'CPPlugin.xml').read_bytes()==(ref/'CP-OLD.xml').read_bytes()
    (ah/'autoconnect.on').touch()
    run('INSTALL',1,'ERROR=AA_AUTOCONNECT_ON')
    (ah/'autoconnect.on').unlink()
    (ch/'CPPlugin.xml').write_text('unexpected')
    run('INSTALL',1,'ERROR=CP_XML_UNKNOWN')
    print('5 host scenarios PASS; flash files untouched; old/new payload byte verified')
